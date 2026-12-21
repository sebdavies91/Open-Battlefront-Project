//====================================================================================
//
//rww - ICARUS callback file, all that can be handled within vm's is handled in here.
//
//====================================================================================

#include "q_shared.h"
#include "bg_public.h"
#include "b_local.h"
#include "../icarus/Q3_Interface.h"
#include "../icarus/Q3_Registers.h"
#include "g_nav.h"
//[dynamicMusic]
#include "g_dynmusic.h"
//[/dynamicMusic]
//[ROFF]
#include "g_roff.h"
//[/ROFF]
//[CoOp]
#include "g_camera.h"
#include "g_campaign.h"
#include "bg_campaign_text.h"
#include "g_savegame.h"
#include "g_ICARUScb.h"
//[/CoOp]

qboolean BG_SabersOff( playerState_t *ps );
extern stringID_table_t WPTable[];
extern stringID_table_t BSTable[];
extern void BG_SetLegsAnimTimer(playerState_t *ps, int time);
extern void BG_SetTorsoAnimTimer(playerState_t *ps, int time);

// Tag parsing mutates the command buffer in-place.
//
// NOTE: This used to be named ParseTags, but some MSVC configurations can
// emit C4028 if a stale/alternate prototype for ParseTags is seen during
// compilation (e.g. via PCH/tooling). Renaming avoids any potential
// prototype collisions while keeping behavior identical.
static qboolean ICARUS_ParseTags(int entID, const char *input, char *output, int size);
//[CoOp]
//[SuperDindon]
extern stringID_table_t TeamTable[];
//[/CoOp]

//[CoOp]
qboolean skippingCutscene = qfalse;  //toggle for cutscene skipping
extern qboolean in_camera;
qboolean	player_locked = qfalse;
extern qboolean WinterGear;
//[ROQFILES]
qboolean	inGameCinematic = qfalse;
//[/ROQFILES]

void ToggleNPCWinterGear(gentity_t *ent);
void GCam_Enable( void );
void GCam_Disable( void );
void GCam_Pan( vec3_t dest, vec3_t panDirection, float duration );
void GCam_Move( vec3_t dest, float duration );
#define MAX_CAMERA_GROUP_SUBJECTS	16
void GCam_Follow( int cameraGroup[MAX_CAMERA_GROUP_SUBJECTS], float speed, float initLerp );

extern void G_LogExit( const char *string );

int GetStringDeclaredVariable( const char *name, char **value );
int GetFloatDeclaredVariable( const char *name, float *value );
int GetVectorDeclaredVariable( const char *name, vec3_t value );
void SetVar( const char *type_name, const char *data );

//used to get the icarus declare varible stuff to work.  Apprenently the engine calls
//don't work.
#define MAX_DECLAREDVARIABLES	32 //I think the engine max is supposed to be 32

struct DeclaredVariable_s
{
	char name[2048];	//name of the varible
	qboolean inuse;		//variable is currently being used or not
	char Data[2048];	//string data for this variable
};

typedef struct DeclaredVariable_s DeclaredVariable_t;

DeclaredVariable_t DeclaredVariables[MAX_DECLAREDVARIABLES] = {{{0}}};
int numDeclaredVariables = 0;
//[/CoOp]

//This is a hack I guess. It's because we can't include the file this enum is in
//unless we're using cpp. But we need it for the interpreter stuff.
//In any case, DO NOT modify this enum.

enum
{
	TK_EOF = -1,
	TK_UNDEFINED,
	TK_COMMENT,
	TK_EOL,
	TK_CHAR,
	TK_STRING,
	TK_INT,
	TK_INTEGER = TK_INT,
	TK_FLOAT,
	TK_IDENTIFIER,
	TK_USERDEF,
};

#include "../icarus/interpreter.h"

extern stringID_table_t animTable [MAX_ANIMATIONS+1];

stringID_table_t setTable[] =
{
	ENUM2STRING(SET_BOBA_JET_PACK),
	ENUM2STRING(SET_CENTERTEXT),
	ENUM2STRING(SET_CLOAK),
	ENUM2STRING(SET_DAMAGEENTITY),
	ENUM2STRING(SET_DISMEMBER_LIMB),
	ENUM2STRING(SET_DISTSQRD_TO_PLAYER),
	ENUM2STRING(SET_FACEGLAD),
	ENUM2STRING(SET_FACEHAPPY),
	ENUM2STRING(SET_FACESHOCKED),
	ENUM2STRING(SET_FACESMILE),
	ENUM2STRING(SET_FIRE_WEAPON_NO_ANIM),
	ENUM2STRING(SET_FORCE_ABSORB),
	ENUM2STRING(SET_FORCE_DRAIN),
	ENUM2STRING(SET_FORCE_GRIP),
	ENUM2STRING(SET_FORCE_HEAL),
	ENUM2STRING(SET_FORCE_LIGHTNING),
	ENUM2STRING(SET_FORCE_MIND_TRICK),
	ENUM2STRING(SET_FORCE_PUSH),
	ENUM2STRING(SET_FORCE_PUSH_FAKE),
	ENUM2STRING(SET_FORCE_RAGE),
	ENUM2STRING(SET_FORCE_SABERTHROW),
	ENUM2STRING(SET_FORCE_SPEED),
	ENUM2STRING(SET_NO_ANGLES),
	ENUM2STRING(SET_OBJECTIVE_SUCCEEDED_NO_UPDATE),
	ENUM2STRING(SET_PLAYERMODEL),
	ENUM2STRING(SET_RAILCENTERTRACKLOCKED),
	ENUM2STRING(SET_RAILCENTERTRACKUNLOCKED),
	ENUM2STRING(SET_SABER1),
	ENUM2STRING(SET_SABER1BLADEOFF),
	ENUM2STRING(SET_SABER1BLADEON),
	ENUM2STRING(SET_SABER1_COLOR1),
	ENUM2STRING(SET_SABER1_COLOR2),
	ENUM2STRING(SET_SABER2),
	ENUM2STRING(SET_SABER2BLADEOFF),
	ENUM2STRING(SET_SABER2BLADEON),
	ENUM2STRING(SET_SABER2_COLOR1),
	ENUM2STRING(SET_SABER2_COLOR2),
	ENUM2STRING(SET_SABER_ORIGIN),
	ENUM2STRING(SET_SECURITY_KEY),
	ENUM2STRING(SET_SKIN),
	ENUM2STRING(SET_VEHICLE),
	ENUM2STRING(SET_COLLIDABLE_ROFFS),

	ENUM2STRING(SET_SPAWNSCRIPT),//0
	ENUM2STRING(SET_USESCRIPT),
	ENUM2STRING(SET_AWAKESCRIPT),
	ENUM2STRING(SET_ANGERSCRIPT),
	ENUM2STRING(SET_ATTACKSCRIPT),
	ENUM2STRING(SET_VICTORYSCRIPT),
	ENUM2STRING(SET_PAINSCRIPT),
	ENUM2STRING(SET_FLEESCRIPT),
	ENUM2STRING(SET_DEATHSCRIPT),
	ENUM2STRING(SET_DELAYEDSCRIPT),
	ENUM2STRING(SET_BLOCKEDSCRIPT),
	ENUM2STRING(SET_FFIRESCRIPT),
	ENUM2STRING(SET_FFDEATHSCRIPT),
	ENUM2STRING(SET_MINDTRICKSCRIPT),
	ENUM2STRING(SET_NO_MINDTRICK),
	ENUM2STRING(SET_ORIGIN),
	ENUM2STRING(SET_TELEPORT_DEST),
	ENUM2STRING(SET_ANGLES),
	ENUM2STRING(SET_XVELOCITY),
	ENUM2STRING(SET_YVELOCITY),
	ENUM2STRING(SET_ZVELOCITY),
	ENUM2STRING(SET_Z_OFFSET),
	ENUM2STRING(SET_ENEMY),
	ENUM2STRING(SET_LEADER),
	ENUM2STRING(SET_NAVGOAL),
	ENUM2STRING(SET_ANIM_UPPER),
	ENUM2STRING(SET_ANIM_LOWER),
	ENUM2STRING(SET_ANIM_BOTH),
	ENUM2STRING(SET_ANIM_HOLDTIME_LOWER),
	ENUM2STRING(SET_ANIM_HOLDTIME_UPPER),
	ENUM2STRING(SET_ANIM_HOLDTIME_BOTH),
	ENUM2STRING(SET_PLAYER_TEAM),
	ENUM2STRING(SET_ENEMY_TEAM),
	ENUM2STRING(SET_BEHAVIOR_STATE),
	ENUM2STRING(SET_BEHAVIOR_STATE),
	ENUM2STRING(SET_HEALTH),
	ENUM2STRING(SET_ARMOR),
	ENUM2STRING(SET_DEFAULT_BSTATE),
	ENUM2STRING(SET_CAPTURE),
	ENUM2STRING(SET_DPITCH),
	ENUM2STRING(SET_DYAW),
	ENUM2STRING(SET_EVENT),
	ENUM2STRING(SET_TEMP_BSTATE),
	ENUM2STRING(SET_COPY_ORIGIN),
	ENUM2STRING(SET_VIEWTARGET),
	ENUM2STRING(SET_WEAPON),
	ENUM2STRING(SET_ITEM),
	ENUM2STRING(SET_WALKSPEED),
	ENUM2STRING(SET_RUNSPEED),
	ENUM2STRING(SET_YAWSPEED),
	ENUM2STRING(SET_AGGRESSION),
	ENUM2STRING(SET_AIM),
	ENUM2STRING(SET_FRICTION),
	ENUM2STRING(SET_GRAVITY),
	ENUM2STRING(SET_IGNOREPAIN),
	ENUM2STRING(SET_IGNOREENEMIES),
	ENUM2STRING(SET_IGNOREALERTS),
	ENUM2STRING(SET_DONTSHOOT),
	ENUM2STRING(SET_DONTFIRE),
	ENUM2STRING(SET_LOCKED_ENEMY),
	ENUM2STRING(SET_NOTARGET),
	ENUM2STRING(SET_LEAN),
	ENUM2STRING(SET_CROUCHED),
	ENUM2STRING(SET_WALKING),
	ENUM2STRING(SET_RUNNING),
	ENUM2STRING(SET_CHASE_ENEMIES),
	ENUM2STRING(SET_LOOK_FOR_ENEMIES),
	ENUM2STRING(SET_FACE_MOVE_DIR),
	{ "SET_FACE_MOVEDIR", SET_FACE_MOVE_DIR },
	ENUM2STRING(SET_ALT_FIRE),
	ENUM2STRING(SET_DONT_FLEE),
	ENUM2STRING(SET_FORCED_MARCH),
	ENUM2STRING(SET_NO_RESPONSE),
	ENUM2STRING(SET_NO_COMBAT_TALK),
	ENUM2STRING(SET_NO_ALERT_TALK),
	ENUM2STRING(SET_UNDYING),
	ENUM2STRING(SET_TREASONED),
	ENUM2STRING(SET_DISABLE_SHADER_ANIM),
	ENUM2STRING(SET_SHADER_ANIM),
	ENUM2STRING(SET_INVINCIBLE),
	ENUM2STRING(SET_NOAVOID),
	ENUM2STRING(SET_SHOOTDIST),
	ENUM2STRING(SET_TARGETNAME),
	ENUM2STRING(SET_TARGET),
	ENUM2STRING(SET_TARGET2),
	ENUM2STRING(SET_LOCATION),
	ENUM2STRING(SET_PAINTARGET),
	ENUM2STRING(SET_TIMESCALE),
	ENUM2STRING(SET_VISRANGE),
	ENUM2STRING(SET_EARSHOT),
	ENUM2STRING(SET_VIGILANCE),
	ENUM2STRING(SET_HFOV),
	ENUM2STRING(SET_VFOV),
	ENUM2STRING(SET_DELAYSCRIPTTIME),
	ENUM2STRING(SET_FORWARDMOVE),
	ENUM2STRING(SET_RIGHTMOVE),
	ENUM2STRING(SET_LOCKYAW),
	ENUM2STRING(SET_SOLID),
	ENUM2STRING(SET_CAMERA_GROUP),
	ENUM2STRING(SET_CAMERA_GROUP_Z_OFS),
	ENUM2STRING(SET_CAMERA_GROUP_TAG),
	ENUM2STRING(SET_LOOK_TARGET),
	ENUM2STRING(SET_ADDRHANDBOLT_MODEL),
	ENUM2STRING(SET_REMOVERHANDBOLT_MODEL),
	ENUM2STRING(SET_ADDLHANDBOLT_MODEL),
	ENUM2STRING(SET_REMOVELHANDBOLT_MODEL),
	ENUM2STRING(SET_FACEAUX),
	ENUM2STRING(SET_FACEBLINK),
	ENUM2STRING(SET_FACEBLINKFROWN),
	ENUM2STRING(SET_FACEFROWN),
	ENUM2STRING(SET_FACENORMAL),
	ENUM2STRING(SET_FACEEYESCLOSED),
	ENUM2STRING(SET_FACEEYESOPENED),
	ENUM2STRING(SET_SCROLLTEXT),
	ENUM2STRING(SET_LCARSTEXT),
	ENUM2STRING(SET_SCROLLTEXTCOLOR),
	ENUM2STRING(SET_CAPTIONTEXTCOLOR),
	ENUM2STRING(SET_CENTERTEXTCOLOR),
	ENUM2STRING(SET_PLAYER_USABLE),
	ENUM2STRING(SET_STARTFRAME),
	ENUM2STRING(SET_ENDFRAME),
	ENUM2STRING(SET_ANIMFRAME),
	ENUM2STRING(SET_LOOP_ANIM),
	ENUM2STRING(SET_INTERFACE),
	ENUM2STRING(SET_SHIELDS),
	ENUM2STRING(SET_NO_KNOCKBACK),
	ENUM2STRING(SET_INVISIBLE),
	ENUM2STRING(SET_VAMPIRE),
	ENUM2STRING(SET_FORCE_INVINCIBLE),
	ENUM2STRING(SET_GREET_ALLIES),
	ENUM2STRING(SET_PLAYER_LOCKED),
	ENUM2STRING(SET_LOCK_PLAYER_WEAPONS),
	ENUM2STRING(SET_NO_IMPACT_DAMAGE),
	ENUM2STRING(SET_PARM1),
	ENUM2STRING(SET_PARM2),
	ENUM2STRING(SET_PARM3),
	ENUM2STRING(SET_PARM4),
	ENUM2STRING(SET_PARM5),
	ENUM2STRING(SET_PARM6),
	ENUM2STRING(SET_PARM7),
	ENUM2STRING(SET_PARM8),
	ENUM2STRING(SET_PARM9),
	ENUM2STRING(SET_PARM10),
	ENUM2STRING(SET_PARM11),
	ENUM2STRING(SET_PARM12),
	ENUM2STRING(SET_PARM13),
	ENUM2STRING(SET_PARM14),
	ENUM2STRING(SET_PARM15),
	ENUM2STRING(SET_PARM16),
	ENUM2STRING(SET_DEFEND_TARGET),
	ENUM2STRING(SET_WAIT),
	ENUM2STRING(SET_COUNT),
	ENUM2STRING(SET_SHOT_SPACING),
	ENUM2STRING(SET_VIDEO_PLAY),
	ENUM2STRING(SET_VIDEO_FADE_IN),
	ENUM2STRING(SET_VIDEO_FADE_OUT),
	ENUM2STRING(SET_REMOVE_TARGET),
	ENUM2STRING(SET_LOADGAME),
	ENUM2STRING(SET_MENU_SCREEN),
	ENUM2STRING(SET_OBJECTIVE_SHOW),
	ENUM2STRING(SET_OBJECTIVE_HIDE),
	ENUM2STRING(SET_OBJECTIVE_SUCCEEDED),
	ENUM2STRING(SET_OBJECTIVE_FAILED),
	//[CoOp]
	ENUM2STRING(SET_OBJECTIVE_LIGHTSIDE),
	//[/CoOp]
	ENUM2STRING(SET_MISSIONFAILED),
	ENUM2STRING(SET_TACTICAL_SHOW),
	ENUM2STRING(SET_TACTICAL_HIDE),
	ENUM2STRING(SET_FOLLOWDIST),
	ENUM2STRING(SET_SCALE),
	ENUM2STRING(SET_OBJECTIVE_CLEARALL),
	ENUM2STRING(SET_MISSIONSTATUSTEXT),
	ENUM2STRING(SET_WIDTH),
	ENUM2STRING(SET_CLOSINGCREDITS),
	ENUM2STRING(SET_SKILL),
	ENUM2STRING(SET_MISSIONSTATUSTIME),
	ENUM2STRING(SET_FULLNAME),
	ENUM2STRING(SET_FORCE_HEAL_LEVEL),
	ENUM2STRING(SET_FORCE_JUMP_LEVEL),
	ENUM2STRING(SET_FORCE_SPEED_LEVEL),
	ENUM2STRING(SET_FORCE_PUSH_LEVEL),
	ENUM2STRING(SET_FORCE_PULL_LEVEL),
	ENUM2STRING(SET_FORCE_MINDTRICK_LEVEL),
	ENUM2STRING(SET_FORCE_GRIP_LEVEL),
	ENUM2STRING(SET_FORCE_LIGHTNING_LEVEL),
	//[CoOp]
	ENUM2STRING(SET_FORCE_RAGE_LEVEL),
	ENUM2STRING(SET_FORCE_PROTECT_LEVEL),
	ENUM2STRING(SET_FORCE_ABSORB_LEVEL),
	ENUM2STRING(SET_FORCE_TEAM_HEAL),	//not in SP, but needed to get the set_force code to work
	ENUM2STRING(SET_FORCE_TEAM_FORCE),	//not in SP, but needed to get the set_force code to work
	ENUM2STRING(SET_FORCE_DRAIN_LEVEL),
	ENUM2STRING(SET_FORCE_SIGHT_LEVEL),
	//[/CoOp]
	ENUM2STRING(SET_SABER_THROW),
	ENUM2STRING(SET_SABER_DEFENSE),
	ENUM2STRING(SET_SABER_OFFENSE),

	ENUM2STRING(SET_VIEWENTITY),
	ENUM2STRING(SET_WATCHTARGET),
	ENUM2STRING(SET_SABERACTIVE),
	ENUM2STRING(SET_ADJUST_AREA_PORTALS),
	ENUM2STRING(SET_DMG_BY_HEAVY_WEAP_ONLY),
	ENUM2STRING(SET_SHIELDED),
	ENUM2STRING(SET_NO_GROUPS),
	ENUM2STRING(SET_FIRE_WEAPON),
	//[CoOp]
	ENUM2STRING(SET_SAFE_REMOVE),
	//[/CoOp]
	ENUM2STRING(SET_INACTIVE),
	ENUM2STRING(SET_FUNC_USABLE_VISIBLE),
	ENUM2STRING(SET_MISSION_STATUS_SCREEN),
	ENUM2STRING(SET_END_SCREENDISSOLVE),
	ENUM2STRING(SET_LOOPSOUND),
	ENUM2STRING(SET_ICARUS_FREEZE),
	ENUM2STRING(SET_ICARUS_UNFREEZE),
	ENUM2STRING(SET_USE_CP_NEAREST),
	ENUM2STRING(SET_MORELIGHT),
	ENUM2STRING(SET_CINEMATIC_SKIPSCRIPT),
	ENUM2STRING(SET_NO_FORCE),
	ENUM2STRING(SET_NO_FALLTODEATH),
	ENUM2STRING(SET_DISMEMBERABLE),
	ENUM2STRING(SET_NO_ACROBATICS),
	ENUM2STRING(SET_MUSIC_STATE),
	ENUM2STRING(SET_USE_SUBTITLES),
	ENUM2STRING(SET_CLEAN_DAMAGING_ENTS),
	ENUM2STRING(SET_HUD),
	//[CoOp]
	ENUM2STRING(SET_NO_PVS_CULL),
	ENUM2STRING(SET_FORCE_PULL),
	ENUM2STRING(SET_WINTER_GEAR),
	ENUM2STRING(SET_RENDER_CULL_RADIUS),
	ENUM2STRING(SET_FORCE_PROTECT),

	//camera scripting commands
	ENUM2STRING(ENABLE),
	ENUM2STRING(MOVE),
	ENUM2STRING(PAN),
	ENUM2STRING(FADE),
	ENUM2STRING(ZOOM),
	ENUM2STRING(DISABLE),
	ENUM2STRING(SHAKE),
	ENUM2STRING(FOLLOW),
	//[/CoOp]

//FIXME: add BOTH_ attributes here too
	{"",	SET_},
};
enum { ACTOR_LIGHT = 1, ACTOR_NOANGLES = 2, ACTOR_FACE = 4, ACTOR_RHAND = 8,
	ACTOR_LHAND = 16, ACTOR_SKIN = 32, ACTOR_DISMEMBER = 64, ACTOR_BLADES = 128, ACTOR_COLORS = 256, ACTOR_LOCKYAW = 512, ACTOR_EYES = 1024, ACTOR_PLAYERWEAPON = 2048 };
typedef struct {
	int changed, light, noAngles, face, faceUntil, eyes, noDismember;
	unsigned int bladeOff[2], colorMask, forcedPowers;
	vec3_t viewAngles;
	qboolean lockedYaw;
	float lockYaw;
	int bladeColor[2][MAX_BLADES];
	char hand[2][MAX_QPATH], skin[MAX_QPATH];
} scriptActorState_t;
static scriptActorState_t scriptActors[MAX_GENTITIES];
static struct { int generation, client, jetpack; } playerWeaponOwners[MAX_GENTITIES];
static gentity_t *CampaignWeaponPlayer(const gentity_t *ent);
extern void WP_RemoveSaber(saberInfo_t *sabers, int saberNum);
extern void ChangeWeapon(gentity_t *ent, int newWeapon);
extern qboolean G_ValidSaberStyle(gentity_t *ent, int style);
extern qboolean WP_UseFirstValidSaberStyle(saberInfo_t *saber1, saberInfo_t *saber2, int holstered, int *style);
extern qboolean G_SaberModelSetup(gentity_t *ent);
extern qboolean G_SetSaber(gentity_t *ent, int saberNum, char *saberName, qboolean siegeOverride);
extern qboolean OBP_AllPlayersHaveClientPlugin(void);
static int scriptGeneration;
static int actorSyncCursor[MAX_CLIENTS];
static qboolean scriptHUD = qtrue, scriptInterface = qtrue;
extern vec4_t textcolor_caption, textcolor_center, textcolor_scroll;

void G_CampaignEntityInit(gentity_t *ent)
{
	int number = (int)(ent - g_entities);
	if (number < 0 || number >= MAX_GENTITIES) return;
	memset(&scriptActors[number], 0, sizeof(scriptActors[number]));
	memset(&playerWeaponOwners[number], 0, sizeof(playerWeaponOwners[number]));
	if (scriptGeneration >= 0x7ffffffe) scriptGeneration = 0;
	ent->s.userInt2 = ++scriptGeneration;
}
static void ScriptActorSend(int recipient, gentity_t *ent, const char *operation)
{
	trap_SendServerCommand(recipient, va("spActor %d %d %s", ent->s.number, ent->s.userInt2, operation));
}
/* A player double keeps its authored identity and tasks. Only its equipment
 * follows the elected campaign player. The existing match flag records an
 * explicit script weapon-none/drop beat across saves. */
static gentity_t *CampaignWeaponPlayer(const gentity_t *ent)
{
	if (!BG_IsCooperativeGametype(g_gametype.integer) || !ent || !ent->inuse ||
		!ent->NPC || !ent->client || ent->s.number < MAX_CLIENTS ||
		ent->s.number >= ENTITYNUM_WORLD || !G_CampaignPlayerDouble(ent)) return NULL;
	return G_CampaignPlayer();
}

/* Match the ordinary player's holdable/skill selection without granting the
 * double a holdable, flight flags, fuel or jetPackOn. Slots 17/18 are boots. */
static int CampaignPlayerJetpack(const gentity_t *player)
{
	static const int skills[6] = { SK_JETPACKA, SK_JETPACKB, SK_JETPACKC,
		SK_JETPACKD, SK_JETPACKE, SK_JETPACKF };
	int group;
	if (!(player->client->ps.stats[STAT_HOLDABLE_ITEMS] & (1u << HI_JETPACK))) return 0;
	for (group = 0; group < 6; ++group) {
		int rank = player->client->skillLevel[skills[group]];
		if (rank >= FORCE_LEVEL_1 && rank <= FORCE_LEVEL_3) return group * 3 + rank;
	}
	return 1;
}

static qboolean CampaignSingleSaberStyle(gentity_t *player, gentity_t *actor, int style)
{
	int checked = style;
	if (style < SS_FAST || style >= SS_NUM_SABER_STYLES ||
		!G_ValidSaberStyle(player, style)) return qfalse;
	WP_UseFirstValidSaberStyle(&actor->client->saber[0], &actor->client->saber[1], 0, &checked);
	return checked == style && !(actor->client->saber[0].stylesForbidden & (1u << style));
}

static int CampaignPlayerSaberStyle(gentity_t *player, gentity_t *actor)
{
	int style;
	saberInfo_t *sabers = actor->client->saber;
	if (sabers[1].model[0]) return SS_DUAL;
	/* A crossguard can have three blades and still be a single saber. */
	if (sabers[0].type == SABER_STAFF || (sabers[0].saberFlags & SFL_TWO_HANDED)) return SS_STAFF;
	style = player->client->ps.fd.saberAnimLevel;
	if (CampaignSingleSaberStyle(player, actor, style)) return style;
	if (CampaignSingleSaberStyle(player, actor, SS_MEDIUM)) return SS_MEDIUM;
	for (style = SS_FAST; style < SS_NUM_SABER_STYLES; ++style)
		if (CampaignSingleSaberStyle(player, actor, style)) return style;
	return SS_NONE; /* No stance is both learned and allowed by this hilt. */
}

static void CampaignPlayerSaberModels(gentity_t *ent, qboolean equipped)
{
	int i;
	for (i = 0; i < MAX_SABERS; ++i) {
		if (ent->client->weaponGhoul2[i])
			trap_G2API_CleanGhoul2Models(&ent->client->weaponGhoul2[i]);
		if (ent->ghoul2 && trap_G2API_HasGhoul2ModelOnIndex(&ent->ghoul2, i + 1))
			trap_G2API_RemoveGhoul2Model(&ent->ghoul2, i + 1);
	}
	if (equipped && ent->ghoul2) G_SaberModelSetup(ent);
}

static qboolean CampaignPlayerHasSaberEntity(const gentity_t *ent)
{
	int i, numbers[2];
	numbers[0] = ent->client->ps.saberEntityNum;
	numbers[1] = ent->client->saberStoredIndex;
	for (i = 0; i < 2; ++i) {
		const gentity_t *saber;
		if (numbers[i] <= 0 || numbers[i] >= ENTITYNUM_WORLD) continue;
		saber = &g_entities[numbers[i]];
		if (saber->inuse && saber->neverFree && saber->r.ownerNum == ent->s.number &&
			saber->classname && !Q_stricmp(saber->classname, "lightsaber")) return qtrue;
	}
	return qfalse;
}

qboolean G_CampaignPlayerWeapon(gentity_t *ent, qboolean initialize)
{
	gentity_t *player = CampaignWeaponPlayer(ent);
	gclient_t *client;
	scriptActorState_t *state;
	qboolean trained, modelsChanged = qfalse, weaponChanged;
	int i, blade, weapon, weapons, previousWeapons, jetpack, style = SS_NONE;
	char published[MAX_INFO_STRING];
	if (!player || !player->client || player->s.number < 0 || player->s.number >= MAX_CLIENTS) return qfalse;
	client = ent->client;
	state = &scriptActors[ent->s.number];
	trained = player->client->ps.fd.forcePowerLevel[FP_SABER_OFFENSE] > FORCE_LEVEL_0;
	if (initialize) {
		ent->NPC->aiFlags |= NPCAI_MATCHPLAYERWEAPON;
		client->ps.saberHolstered = player->client->ps.saberHolstered;
	}
	/* This bit adds no save-record fields. The current owner is re-elected
	 * while resending actor cosmetics after a checkpoint or late connection. */
	state->changed |= ACTOR_PLAYERWEAPON;
	jetpack = CampaignPlayerJetpack(player);
	if (playerWeaponOwners[ent->s.number].generation != ent->s.userInt2 ||
		playerWeaponOwners[ent->s.number].client != player->s.number + 1 ||
		playerWeaponOwners[ent->s.number].jetpack != jetpack) {
		playerWeaponOwners[ent->s.number].generation = ent->s.userInt2;
		playerWeaponOwners[ent->s.number].client = player->s.number + 1;
		playerWeaponOwners[ent->s.number].jetpack = jetpack;
		ScriptActorSend(-1, ent, va("playerweapon %d %d", player->s.number, jetpack));
	}
	client->ps.fd.forcePowerLevel[FP_SABER_OFFENSE] = player->client->ps.fd.forcePowerLevel[FP_SABER_OFFENSE];
	if (trained) client->ps.fd.forcePowersKnown |= 1u << FP_SABER_OFFENSE;
	else client->ps.fd.forcePowersKnown &= ~(1u << FP_SABER_OFFENSE);
	published[0] = 0;
	if (trained) trap_GetConfigstring(CS_PLAYERS + player->s.number, published, sizeof(published));
	for (i = 0; i < MAX_SABERS; ++i) {
		const saberInfo_t *selected = &player->client->saber[i];
		const char *name = trained && selected->model[0] ? selected->name : "none";
		if (!trained || !selected->model[0]) {
			if (client->saber[i].model[0]) { WP_RemoveSaber(client->saber, i); modelsChanged = qtrue; }
		} else if (Q_stricmp(client->saber[i].name, name) ||
			Q_stricmp(client->saber[i].model, selected->model)) {
			G_SetSaber(ent, i, (char *)name, qtrue);
			modelsChanged = qtrue;
		}
		if (client->saber[i].model[0]) {
			const char *value = Info_ValueForKey(published, i ? "c2" : "c1");
			int color = *value ? atoi(value) : selected->blade[0].color;
			if (color < 0 || color >= NUM_SABER_COLORS) color = selected->blade[0].color;
			for (blade = 0; blade < client->saber[i].numBlades && blade < MAX_BLADES; ++blade)
				client->saber[i].blade[blade].color = (saber_colors_t)color;
		}
	}
	if (modelsChanged || initialize) {
		ent->s.npcSaber1 = client->saber[0].model[0] ? G_ModelIndex(va("@%s", client->saber[0].name)) : 0;
		ent->s.npcSaber2 = client->saber[1].model[0] ? G_ModelIndex(va("@%s", client->saber[1].name)) : 0;
	}
	if (trained) style = CampaignPlayerSaberStyle(player, ent);
	client->ps.fd.saberAnimLevelBase = client->ps.fd.saberAnimLevel = client->ps.fd.saberDrawAnimLevel = style;
	client->saberCycleQueue = 0;
	weapon = trained && style != SS_NONE ? WP_SABER : player->client->ps.weapon;
	if (weapon < WP_NONE || weapon >= WP_NUM_WEAPONS || (!trained && weapon == WP_SABER) ||
		(trained && style == SS_NONE)) weapon = WP_NONE;
	if (!(ent->NPC->aiFlags & NPCAI_MATCHPLAYERWEAPON)) weapon = WP_NONE;
	weapons = weapon == WP_NONE ? 0 : (1u << weapon);
	previousWeapons = client->ps.stats[STAT_WEAPONS];
	weaponChanged = client->ps.weapon != weapon;
	if (weaponChanged || previousWeapons != weapons) {
		if (weapon != WP_NONE) {
			gitem_t *item = BG_FindItemForWeapon((weapon_t)weapon);
			if (item) RegisterItem(item);
			client->ps.ammo[weaponData[weapon].ammoIndex] = 999;
			ChangeWeapon(ent, weapon);
		}
		client->ps.weapon = weapon;
		client->ps.stats[STAT_WEAPONS] = weapons;
		client->ps.weaponstate = WEAPON_READY;
		if (previousWeapons != weapons && OBP_AllPlayersHaveClientPlugin())
			G_AddEvent(ent, EV_WEAPINVCHANGE, weapons);
	}
	client->pers.cmd.weapon = weapon;
	ent->s.weapon = weapon;
	client->ps.eFlags &= ~EF_DUAL_WEAPONS;
	client->ps.eFlags2 &= ~EF2_WP_OPTION_MASK;
	if (!trained && weapon != WP_NONE) {
		client->ps.eFlags |= player->client->ps.eFlags & EF_DUAL_WEAPONS;
		client->ps.eFlags2 |= player->client->ps.eFlags2 & EF2_WP_OPTION_MASK;
	}
	if (weapon != WP_SABER) {
		client->ps.saberHolstered = 2;
		client->ps.saberInFlight = qfalse;
		for (i = 0; i < MAX_SABERS; ++i) {
			BG_SI_Deactivate(&client->saber[i]);
			BG_SI_SetLength(&client->saber[i], 0);
		}
	}
	ent->s.saberHolstered = client->ps.saberHolstered;
	ent->s.saberInFlight = client->ps.saberInFlight;
	if (modelsChanged || weaponChanged || (weapon != WP_SABER &&
		(client->weaponGhoul2[0] || client->weaponGhoul2[1])))
		CampaignPlayerSaberModels(ent, weapon == WP_SABER);
	/* Never recycle an actor's already-owned thrown/dropped/script-positioned
	 * saber just because its selected hilt changed. */
	if (weapon == WP_SABER && !CampaignPlayerHasSaberEntity(ent)) WP_SaberInitBladeData(ent);
	return qtrue;
}

static qboolean ScriptResourceName(const char *name)
{
	const char *p;
	if (!name || !*name || strlen(name) >= MAX_QPATH || name[0] == '/' || strstr(name, "..")) return qfalse;
	for (p = name; *p; ++p)
		if (*p <= ' ' || *p == '"' || *p == ';' || *p == '\\') return qfalse;
	return qtrue;
}
static void ScriptText(const char *kind, const char *text, int duration)
{
	char safe[700];
	int i;
	Q_strncpyz(safe, text ? text : "", sizeof(safe));
	for (i = 0; safe[i]; ++i) if ((unsigned char)safe[i] < 32 || safe[i] == '"' || safe[i] == '\\') safe[i] = ' ';
	trap_SendServerCommand(-1, va("spText %s \"%s\" %d", kind, safe, duration));
}
static void ScriptActorSyncOne(int recipient, gentity_t *ent)
{
	scriptActorState_t *state = &scriptActors[ent->s.number];
	int saber, blade;
	if (state->changed & ACTOR_PLAYERWEAPON) {
		gentity_t *player = CampaignWeaponPlayer(ent);
		if (player && player->client) ScriptActorSend(recipient, ent, va("playerweapon %d %d", player->s.number, CampaignPlayerJetpack(player)));
	}
	if (state->changed & ACTOR_LIGHT) ScriptActorSend(recipient, ent, va("light %d", state->light));
	if (state->changed & ACTOR_NOANGLES) ScriptActorSend(recipient, ent, va("noangles %d", state->noAngles));
	if (state->changed & ACTOR_EYES)
		ScriptActorSend(recipient, ent, va("face %s -1", GetStringForID(setTable, state->eyes)));
	if ((state->changed & ACTOR_FACE) && state->faceUntil >= level.time)
		ScriptActorSend(recipient, ent, va("face %s %d", GetStringForID(setTable, state->face), state->faceUntil - level.time));
	if (state->changed & ACTOR_RHAND) ScriptActorSend(recipient, ent, va("hand 0 \"%s\"", state->hand[0][0] ? state->hand[0] : "none"));
	if (state->changed & ACTOR_LHAND) ScriptActorSend(recipient, ent, va("hand 1 \"%s\"", state->hand[1][0] ? state->hand[1] : "none"));
	if (state->changed & ACTOR_SKIN) ScriptActorSend(recipient, ent, va("skin \"%s\"", state->skin));
	if (state->changed & ACTOR_BLADES)
		for (saber = 0; saber < 2; ++saber) ScriptActorSend(recipient, ent, va("blades %d %u", saber, state->bladeOff[saber]));
	if (state->changed & ACTOR_COLORS)
		for (saber = 0; saber < 2; ++saber)
			for (blade = 0; blade < MAX_BLADES; ++blade)
				if (state->colorMask & (1u << (saber * MAX_BLADES + blade))) ScriptActorSend(recipient, ent, va("color %d %d %d", saber, blade, state->bladeColor[saber][blade]));
}
void G_CampaignActorSync(int clientNum)
{
	if (clientNum < 0 || clientNum >= level.maxclients) return;
	actorSyncCursor[clientNum] = 0;
	trap_SendServerCommand(clientNum, va("spHud %d", scriptHUD));
	trap_SendServerCommand(clientNum, va("spInterface %d", scriptInterface));
	trap_SendServerCommand(clientNum, va("spTextColor caption %f %f %f %f", textcolor_caption[0], textcolor_caption[1], textcolor_caption[2], textcolor_caption[3]));
	trap_SendServerCommand(clientNum, va("spTextColor center %f %f %f %f", textcolor_center[0], textcolor_center[1], textcolor_center[2], textcolor_center[3]));
	trap_SendServerCommand(clientNum, va("spTextColor scroll %f %f %f %f", textcolor_scroll[0], textcolor_scroll[1], textcolor_scroll[2], textcolor_scroll[3]));
	Q3_RemoteViewSync(clientNum);
}
static void ScriptActorFlushSync(int clientNum)
{
	int i;
	if (clientNum < 0 || clientNum >= level.maxclients || actorSyncCursor[clientNum] < 0) return;
	for (i = actorSyncCursor[clientNum]; i < level.num_entities; ++i)
		if (g_entities[i].inuse && scriptActors[i].changed)
		{
			ScriptActorSyncOne(clientNum, &g_entities[i]);
			actorSyncCursor[clientNum] = i + 1;
			return; // Bound reliable traffic while a late client catches up.
		}
	actorSyncCursor[clientNum] = -1;
}
qboolean Q3_ScriptDismemberable(const gentity_t *ent)
{
	return !ent || ent->s.number < 0 || ent->s.number >= MAX_GENTITIES || !scriptActors[ent->s.number].noDismember;
}
qboolean Q3_ScriptBladeOff(const gentity_t *ent, int saber, int blade)
{
	return ent && ent->s.number >= 0 && ent->s.number < MAX_GENTITIES && saber >= 0 && saber < 2 && blade >= 0 && blade < MAX_BLADES &&
		(scriptActors[ent->s.number].bladeOff[saber] & (1u << blade)) != 0;
}
static void ScriptHandModel(int entID, int hand, const char *name)
{
	scriptActorState_t *state = &scriptActors[entID];
	if (!name || !*name || !Q_stricmp(name, "none") || !Q_stricmp(name, "null")) name = "";
	else if (!ScriptResourceName(name)) return;
    if (*name && !G_CampaignPlayerSaberAllowed(&g_entities[entID])) {
        const gclient_t *client = g_entities[entID].client;
        if (Q_stristr(name, "/saber") ||
            (client && (!Q_stricmp(name, client->saber[0].model) ||
                        !Q_stricmp(name, client->saber[1].model)))) name = "";
    }
	Q_strncpyz(state->hand[hand], name, sizeof(state->hand[hand]));
	state->changed |= hand ? ACTOR_LHAND : ACTOR_RHAND;
	if (*name) G_ModelIndex(name);
	ScriptActorSend(-1, &g_entities[entID], va("hand %d \"%s\"", hand, *name ? name : "none"));
}


//[dynamicMusic]
stringID_table_t DMSTable[] =
{
	{"NULL",-1},
	ENUM2STRING(DM_AUTO),	//# let the game determine the dynamic music as normal
	ENUM2STRING(DM_SILENCE),	//# stop the music
	ENUM2STRING(DM_EXPLORE),	//# force the exploration music to play
	ENUM2STRING(DM_ACTION),	//# force the action music to play
	ENUM2STRING(DM_BOSS),	//# force the boss battle music to play (if there is any)
	ENUM2STRING(DM_DEATH),	//# force the "player dead" music to play
	{"", -1}
};
//[/dynamicMusic]

void Q3_TaskIDClear( int *taskID )
{
	*taskID = -1;
}

void G_DebugPrint(int level, const char* format, ...)
{
	va_list		argptr;
	char		text[1024];

#ifndef _DEBUG
	if (g_developer.integer != 2)
		return;
#endif

	va_start(argptr, format);
	Q_vsnprintf(text, sizeof(text), format, argptr);
	va_end(argptr);

	switch (level)
	{
	case WL_ERROR:
		G_Printf(S_COLOR_RED "ERROR: %s", text);
		break;

	case WL_WARNING:
		G_Printf(S_COLOR_YELLOW "WARNING: %s", text);
		break;

	case WL_DEBUG:
	{
		int		entNum = 0;
		char* buffer;


		if (sscanf(text, "%d", &entNum) != 1) {
			entNum = 0;
		}

		buffer = (char*)text + 5;

		if (entNum < 0 || entNum >= MAX_GENTITIES)
			entNum = 0;

		G_Printf(S_COLOR_BLUE "DEBUG: %s(%d): %s\n", g_entities[entNum].script_targetname, entNum, buffer);
		break;
	}

	default:
	case WL_VERBOSE:
		G_Printf(S_COLOR_GREEN "INFO: %s", text);
		break;
	}
}


/*
-------------------------
Q3_GetAnimLower
-------------------------
*/
static char *Q3_GetAnimLower( gentity_t *ent )
{
	int anim = 0;

	if ( ent->client == NULL )
	{
		G_DebugPrint( WL_WARNING, "Q3_GetAnimLower: attempted to read animation state off non-client!\n" );
		return NULL;
	}

	anim = ent->client->ps.legsAnim;

	return (char *)animTable[anim].name;
}

/*
-------------------------
Q3_GetAnimUpper
-------------------------
*/
static char *Q3_GetAnimUpper( gentity_t *ent )
{
	int anim = 0;

	if ( ent->client == NULL )
	{
		G_DebugPrint( WL_WARNING, "Q3_GetAnimUpper: attempted to read animation state off non-client!\n" );
		return NULL;
	}

	anim = ent->client->ps.torsoAnim;

	return (char *)animTable[anim].name;
}

/*
-------------------------
Q3_GetAnimBoth
-------------------------
*/
static char *Q3_GetAnimBoth( gentity_t *ent )
{
 	char	*lowerName, *upperName;

	lowerName = Q3_GetAnimLower( ent );
	upperName = Q3_GetAnimUpper( ent );

	if ( !lowerName || !lowerName[0] )
	{
		G_DebugPrint( WL_WARNING, "Q3_GetAnimBoth: NULL legs animation string found!\n" );
		return NULL;
	}

	if ( !upperName || !upperName[0] )
	{
		G_DebugPrint( WL_WARNING, "Q3_GetAnimBoth: NULL torso animation string found!\n" );
		return NULL;
	}

	if ( Q_stricmp( lowerName, upperName ) )
	{
#ifdef _DEBUG	// sigh, cut down on tester reports that aren't important
		G_DebugPrint( WL_WARNING, "Q3_GetAnimBoth: legs and torso animations did not match : returning legs\n" );
#endif
	}

	return lowerName;
}


//[CoOp]
//Finds the sound time of a given sound file based of the length of the subtitle string
// Determine voice waits from the packaged audio, without a renderer or a client
// acknowledgement. The subtitle estimate remains the fallback for absent media.
typedef struct { char name[MAX_QPATH]; int milliseconds; } scriptVoiceTime_t;
static scriptVoiceTime_t scriptVoiceTimes[128];
static int scriptVoiceTimeCursor;
static unsigned int SoundLE32(const unsigned char *p)
{
	return (unsigned int)p[0] | ((unsigned int)p[1] << 8) | ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}
static int ScriptAudioDuration(const unsigned char *data, int length)
{
	int offset, frames = 0;
	double seconds = 0;
	if (length >= 12 && !memcmp(data, "RIFF", 4) && !memcmp(data + 8, "WAVE", 4))
	{
		unsigned int byteRate = 0, dataBytes = 0;
		for (offset = 12; offset <= length - 8; )
		{
			unsigned int size = SoundLE32(data + offset + 4);
			if (size > (unsigned int)(length - offset - 8)) return 0;
			if (!memcmp(data + offset, "fmt ", 4) && size >= 16 && (data[offset+8] == 1 || data[offset+8] == 3))
				byteRate = SoundLE32(data + offset + 16);
			else if (!memcmp(data + offset, "data", 4)) dataBytes = size;
			offset += 8 + size + (size & 1);
		}
		if (!byteRate || !dataBytes) return 0;
		seconds = (double)dataBytes / byteRate;
	}
	else
	{
		static const int rates[3] = {44100, 48000, 32000};
		static const int bitrates1[16] = {0,32,40,48,56,64,80,96,112,128,160,192,224,256,320,0};
		static const int bitrates2[16] = {0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,0};
		offset = 0;
		if (length >= 10 && !memcmp(data, "ID3", 3))
		{
			if ((data[6] | data[7] | data[8] | data[9]) & 0x80) return 0;
			offset = 10 + ((int)data[6] << 21) + ((int)data[7] << 14) + ((int)data[8] << 7) + data[9];
			if (data[5] & 0x10) offset += 10;
			if (offset > length) return 0;
		}
		while (offset <= length - 4)
		{
			const unsigned char *h = data + offset;
			int version = (h[1] >> 3) & 3, layer = (h[1] >> 1) & 3;
			int bitrate = h[2] >> 4, rateIndex = (h[2] >> 2) & 3, rate, size, samples;
			if (h[0] != 255 || (h[1] & 0xe0) != 0xe0 || version == 1 || layer != 1 || !bitrate || bitrate == 15 || rateIndex == 3)
			{
				if (frames || offset > 65536) break;
				++offset; continue;
			}
			rate = rates[rateIndex] >> (version == 3 ? 0 : version == 2 ? 1 : 2);
			bitrate = (version == 3 ? bitrates1[bitrate] : bitrates2[bitrate]) * 1000;
			samples = version == 3 ? 1152 : 576;
			size = (version == 3 ? 144 : 72) * bitrate / rate + ((h[2] >> 1) & 1);
			if (size < 4 || size > length - offset) break;
			seconds += (double)samples / rate;
			++frames; offset += size;
		}
		if (frames < 2) return 0;
	}
	if (!(seconds > 0 && seconds <= 3600)) return 0;
	return (int)ceil(seconds * 1000);
}
static int ScriptSoundDuration(const char *name)
{
	fileHandle_t handle = 0;
	char path[MAX_QPATH];
	int length = -1, i, result = 0;
	unsigned char *bytes;
	scriptVoiceTime_t *cache;
	if (!ScriptResourceName(name)) return 0;
	for (i = 0; i < 128; ++i) if (!Q_stricmp(scriptVoiceTimes[i].name, name)) return scriptVoiceTimes[i].milliseconds;
	Q_strncpyz(path, name, sizeof(path));
	if (strrchr(path, '.')) length = trap_FS_FOpenFile(path, &handle, FS_READ);
	else
	{
		if (strlen(name) + 4 >= sizeof(path)) return 0;
		Com_sprintf(path, sizeof(path), "%s.wav", name); length = trap_FS_FOpenFile(path, &handle, FS_READ);
		if (!handle) { Com_sprintf(path, sizeof(path), "%s.mp3", name); length = trap_FS_FOpenFile(path, &handle, FS_READ); }
	}
	if (handle && length >= 4 && length <= 4 * 1024 * 1024)
	{
		bytes = (unsigned char *)BG_TempAlloc(length);
		trap_FS_Read(bytes, length, handle);
		result = ScriptAudioDuration(bytes, length);
		BG_TempFree(length);
	}
	if (handle) trap_FS_FCloseFile(handle);
	cache = &scriptVoiceTimes[scriptVoiceTimeCursor++ % 128];
	Q_strncpyz(cache->name, name, sizeof(cache->name)); cache->milliseconds = result;
	return result;
}

int Icarus_SoundTime(char soundName[MAX_QPATH])
{
	char subtitle[1024], map[MAX_QPATH];
	int duration = ScriptSoundDuration(soundName);
	if (duration > 0) return duration;
	trap_Cvar_VariableStringBuffer("mapname", map, sizeof(map));
	if (!BG_CampaignSubtitleText(map, soundName, subtitle, sizeof(subtitle),
		trap_SP_GetStringTextString)) return 5000;
	duration = (int)strlen(subtitle) * 65;
	return duration < 1000 ? 1000 : duration > 30000 ? 30000 : duration;
}
//[/CoOp]


int Q3_PlaySound( int taskID, int entID, const char *name, const char *channel )
{
	gentity_t		*ent;
	char			finalName[MAX_QPATH];
	soundChannel_t	voice_chan = CHAN_VOICE; // set a default so the compiler doesn't bitch
	qboolean		type_voice = qfalse;
	int				soundHandle;
	qboolean		bBroadcast;

	if (entID < 0 || entID >= MAX_GENTITIES || !name || !channel || !ScriptResourceName(name)) return qtrue;
	ent = &g_entities[entID];
	Q_strncpyz( finalName, name, MAX_QPATH );
	Q_strupr(finalName);
	//G_AddSexToMunroString( finalName, qtrue );

	COM_StripExtension( (const char *)finalName, finalName );

	soundHandle = G_SoundIndex( (char *) finalName );
	bBroadcast = qfalse;

	if ( ( Q_stricmp( channel, "CHAN_ANNOUNCER" ) == 0 ) || (ent->classname && Q_stricmp("target_scriptrunner", ent->classname ) == 0) ) {
		bBroadcast = qtrue;
	}


	// moved here from further down so I can easily check channel-type without code dup...
	//
	if ( Q_stricmp( channel, "CHAN_VOICE" ) == 0 )
	{
		voice_chan = CHAN_VOICE;
		type_voice = qtrue;
	}
	else if ( Q_stricmp( channel, "CHAN_VOICE_ATTEN" ) == 0 )
	{
		voice_chan = CHAN_AUTO;//CHAN_VOICE_ATTEN;
		type_voice = qtrue;
	}
	else if ( Q_stricmp( channel, "CHAN_VOICE_GLOBAL" ) == 0 ) // this should broadcast to everyone, put only casue animation on G_SoundOnEnt...
	{
		//[CoOp]
		//play CHAN_VOICE_GLOBAL on correct channel
		voice_chan = CHAN_VOICE_GLOBAL;
		//voice_chan = CHAN_AUTO;//CHAN_VOICE_GLOBAL;
		//[/CoOp]
		type_voice = qtrue;
		bBroadcast = qtrue;
	}

	// if we're in-camera, check for skipping cinematic and ifso, no subtitle print (since screen is not being
	//	updated anyway during skipping). This stops leftover subtitles being left onscreen after unskipping.
	//
	/*
	if (!in_camera ||
		(!g_skippingcin || !g_skippingcin->integer)
		)	// paranoia towards project end <g>
	{
		// Text on
		// certain NPC's we always want to use subtitles regardless of subtitle setting
		if (g_subtitles->integer == 1 || (ent->NPC && (ent->NPC->scriptFlags & SCF_USE_SUBTITLES) ) ) // Show all text
		{
			if ( in_camera)	// Cinematic
			{					
				trap_SendServerCommand( -1, va("ct \"%s\" %i", finalName, soundHandle) );
			}
			else //if (precacheWav[i].speaker==SP_NONE)	//  lower screen text
			{
				sharedEntity_t		*ent2 = SV_GentityNum(0);
				// the numbers in here were either the original ones Bob entered (350), or one arrived at from checking the distance Chell stands at in stasis2 by the computer core that was submitted as a bug report...
				//
				if (bBroadcast || (DistanceSquared(ent->currentOrigin, ent2->currentOrigin) < ((voice_chan == CHAN_VOICE_ATTEN)?(350 * 350):(1200 * 1200)) ) )
				{
					trap_SendServerCommand( -1, va("ct \"%s\" %i", finalName, soundHandle) );
				}
			}
		}
		// Cinematic only
		else if (g_subtitles->integer == 2) // Show only talking head text and CINEMATIC
		{
			if ( in_camera)	// Cinematic text
			{							
				trap_SendServerCommand( -1, va("ct \"%s\" %i", finalName, soundHandle));
			}
		}

	}
	*/

	if ( type_voice )
	{
		char buf[128];
		float tFVal = 0;

		trap_Cvar_VariableStringBuffer("timescale", buf, sizeof(buf));

		tFVal = atof(buf);


		if ( tFVal > 1.0f )
		{//Skip the damn sound!
			return qtrue;
		}
		else
		{
			//This the voice channel
			//[CoOp]
			//these should be playing on the entity in question, not a temp entity
			G_EntitySound( ent, voice_chan, G_SoundIndex((char *) finalName) );
			//G_Sound( ent, voice_chan, G_SoundIndex((char *) finalName) );
			//[/CoOp]
		}
		//Remember we're waiting for this
		trap_ICARUS_TaskIDSet( ent, TID_CHAN_VOICE, taskID );
		//[CoOp]
		//Set sound debounce time
		ent->IcarusSoundTime = level.time + Icarus_SoundTime(finalName);
		if (BG_IsCooperativeGametype(g_gametype.integer) && !skippingCutscene)
			trap_SendServerCommand(-1, va("spCaption %d %d %d \"%s\"", entID, ent->IcarusSoundTime - level.time,
				(bBroadcast ? 1 : 0) | ((ent->NPC && (ent->NPC->scriptFlags & SCF_USE_SUBTITLES)) ? 2 : 0), finalName));
		//[/CoOp]
		return qfalse;
	}

	if ( bBroadcast )
	{//Broadcast the sound
		gentity_t	*te;

		te = G_TempEntity( ent->r.currentOrigin, EV_GLOBAL_SOUND );
		te->s.eventParm = soundHandle;
		te->r.svFlags |= SVF_BROADCAST;
	}
	else
	{
		G_Sound( ent, CHAN_AUTO, soundHandle );
	}

	return qtrue;
}

/*
-------------------------
Q3_Play
-------------------------
*/
void Q3_Play(int taskID, int entID, const char *type, const char *name)
{
	gentity_t *ent;
	if (entID < 0 || entID >= MAX_GENTITIES || !type || !name) return;
	ent = &g_entities[entID];
	trap_ICARUS_TaskIDSet(ent, TID_MOVE_NAV, taskID);
	if (!ent->inuse || Q_stricmp(type, "PLAY_ROFF") || !G_LoadRoff(name))
	{
		// A rejected resource must finish its wait instead of blocking the script.
		trap_ICARUS_TaskIDComplete(ent, TID_MOVE_NAV);
		return;
	}
	ent->roffname = G_NewString(name);
	ent->roff_ctr = 0;
	ent->next_roff_time = level.time > 0 ? level.time : 1;
	VectorCopy(ent->r.currentOrigin, ent->pos1);
	VectorCopy(ent->r.currentAngles, ent->pos2);
	trap_LinkEntity(ent);
}

/*
=============
anglerCallback

Utility function
=============
*/
void anglerCallback( gentity_t *ent )
{
	//Complete the task
	trap_ICARUS_TaskIDComplete( ent, TID_ANGLE_FACE );

	//Set the currentAngles, clear all movement
	VectorMA( ent->s.apos.trBase, (ent->s.apos.trDuration*0.001f), ent->s.apos.trDelta, ent->r.currentAngles );
	VectorCopy( ent->r.currentAngles, ent->s.apos.trBase );
	VectorClear( ent->s.apos.trDelta );
	ent->s.apos.trDuration = 1;
	ent->s.apos.trType = TR_STATIONARY;
	ent->s.apos.trTime = level.time;

	//Stop thinking
	ent->reached = 0;
	if ( ent->think == anglerCallback )
	{
		ent->think = 0;
	}

	//link
	trap_LinkEntity( ent );
}

void MatchTeam( gentity_t *teamLeader, int moverState, int time );
void Blocked_Mover( gentity_t *ent, gentity_t *other );

/*
=============
moverCallback

Utility function
=============
*/
void moverCallback( gentity_t *ent )
{	//complete the task
	trap_ICARUS_TaskIDComplete( ent, TID_MOVE_NAV );
	
	// play sound
	ent->s.loopSound = 0;//stop looping sound
	ent->s.loopIsSoundset = qfalse;
	G_PlayDoorSound( ent, BMS_END );//play end sound

	if ( ent->moverState == MOVER_1TO2 ) 
	{//reached open
		// reached pos2
		MatchTeam( ent, MOVER_POS2, level.time );
		//SetMoverState( ent, MOVER_POS2, level.time );
	} 
	else if ( ent->moverState == MOVER_2TO1 ) 
	{//reached closed
		MatchTeam( ent, MOVER_POS1, level.time );
		//SetMoverState( ent, MOVER_POS1, level.time );
	}

	if ( ent->blocked == Blocked_Mover )
	{
		ent->blocked = 0;
	}

//	if ( !Q_stricmp( "misc_model_breakable", ent->classname ) && ent->physicsBounce )
//	{//a gravity-affected model
//		misc_model_breakable_gravity_init( ent, qfalse );
//	}
}

void Blocked_Mover( gentity_t *ent, gentity_t *other )
{
	// remove anything other than a client -- no longer the case

	// don't remove security keys or goodie keys
	if ( other->s.eType == ET_ITEM )
	{
		// should we be doing anything special if a key blocks it... move it somehow..?
	}
	// if your not a client, or your a dead client remove yourself...
	else if ( other->s.number && (!other->client || (other->client && other->health <= 0 && other->r.contents == CONTENTS_CORPSE && !other->message)) )
	{
		//if ( !other->taskManager || !other->taskManager->IsRunning() )
		{
			// if an item or weapon can we do a little explosion..?
			G_FreeEntity( other );
			return;
		}
	}

	if ( ent->damage ) {
		G_Damage( other, ent, ent, NULL, NULL, ent->damage, 0, MOD_CRUSH );
	}
}

/*
=============
moveAndRotateCallback

Utility function
=============
*/
void moveAndRotateCallback( gentity_t *ent )
{
	//stop turning
	anglerCallback( ent );
	//stop moving
	moverCallback( ent );
}

/*
=============
Q3_Lerp2Start

Lerps the origin of an entity to its starting position
=============
*/
void Q3_Lerp2Start( int entID, int taskID, float duration )
{
	gentity_t	*ent = &g_entities[entID];

	if(!ent)
	{	
		G_DebugPrint( WL_WARNING, "Q3_Lerp2Start: invalid entID %d\n", entID);
		return;
	}
	
	if ( ent->client || Q_stricmp(ent->classname, "target_scriptrunner") == 0 )
	{
		G_DebugPrint( WL_ERROR, "Q3_Lerp2Start: ent %d is NOT a mover!\n", entID);
		return;
	}

	if ( ent->s.eType != ET_MOVER )
	{
		ent->s.eType = ET_MOVER;
	}

	//FIXME: set up correctly!!!
	ent->moverState = MOVER_2TO1;
	ent->s.eType = ET_MOVER;
	ent->reached = moverCallback;		//Callsback the the completion of the move
	if ( ent->damage )
	{
		ent->blocked = Blocked_Mover;
	}

	ent->s.pos.trDuration = duration * 10;	//In seconds
	ent->s.pos.trTime = level.time;
	
	trap_ICARUS_TaskIDSet( ent, TID_MOVE_NAV, taskID );
	// starting sound
	G_PlayDoorLoopSound( ent );
	G_PlayDoorSound( ent, BMS_START );	//??

	trap_LinkEntity( ent );
}

/*
=============
Q3_Lerp2End

Lerps the origin of an entity to its ending position
=============
*/
void Q3_Lerp2End( int entID, int taskID, float duration )
{
	gentity_t	*ent = &g_entities[entID];

	if(!ent)
	{
		G_DebugPrint( WL_WARNING, "Q3_Lerp2End: invalid entID %d\n", entID);
		return;
	}
	
	if ( ent->client || Q_stricmp(ent->classname, "target_scriptrunner") == 0 )
	{
		G_DebugPrint( WL_ERROR, "Q3_Lerp2End: ent %d is NOT a mover!\n", entID);
		return;
	}

	if ( ent->s.eType != ET_MOVER )
	{
		ent->s.eType = ET_MOVER;
	}

	//FIXME: set up correctly!!!
	ent->moverState = MOVER_1TO2;
	ent->s.eType = ET_MOVER;
	ent->reached = moverCallback;		//Callsback the the completion of the move
	if ( ent->damage )
	{
		ent->blocked = Blocked_Mover;
	}

	ent->s.pos.trDuration = duration * 10;	//In seconds
	ent->s.time = level.time;
	
	trap_ICARUS_TaskIDSet( ent, TID_MOVE_NAV, taskID );
	// starting sound
	G_PlayDoorLoopSound( ent );
	G_PlayDoorSound( ent, BMS_START );	//??

	trap_LinkEntity( ent );
}

void InitMoverTrData( gentity_t *ent );

/*
=============
Q3_Lerp2Pos

Lerps the origin and angles of an entity to the destination values

=============
*/
void Q3_Lerp2Pos( int taskID, int entID, vec3_t origin, vec3_t angles, float duration )
{
	gentity_t	*ent = &g_entities[entID];
	vec3_t		ang;
	int			i;
	moverState_t moverState;

	if(!ent)
	{
		G_DebugPrint( WL_WARNING, "Q3_Lerp2Pos: invalid entID %d\n", entID);
		return;
	}
	
	if ( ent->client || Q_stricmp(ent->classname, "target_scriptrunner") == 0 )
	{
		G_DebugPrint( WL_ERROR, "Q3_Lerp2Pos: ent %d is NOT a mover!\n", entID);
		return;
	}

	if ( ent->s.eType != ET_MOVER )
	{
		ent->s.eType = ET_MOVER;
	}

	//Don't allow a zero duration
	if ( duration == 0 )
		duration = 1;

	//
	// Movement

	moverState = ent->moverState;

	if ( moverState == MOVER_POS1 || moverState == MOVER_2TO1 )
	{
		VectorCopy( ent->r.currentOrigin, ent->pos1 );
		VectorCopy( origin, ent->pos2 );

		moverState = MOVER_1TO2;
	}
	else
	{
		VectorCopy( ent->r.currentOrigin, ent->pos2 );
		VectorCopy( origin, ent->pos1 );

		moverState = MOVER_2TO1;
	}

	InitMoverTrData( ent );

	ent->s.pos.trDuration = duration;

	// start it going
	MatchTeam( ent, moverState, level.time );
	//SetMoverState( ent, moverState, level.time );

	//Only do the angles if specified
	if ( angles != NULL )
	{
		//
		// Rotation

		for ( i = 0; i < 3; i++ )
		{
			ang[i] = AngleDelta( angles[i], ent->r.currentAngles[i] );
			ent->s.apos.trDelta[i] = ( ang[i] / ( duration * 0.001f ) );
		}

		VectorCopy( ent->r.currentAngles, ent->s.apos.trBase );

		if ( ent->alt_fire )
		{
			ent->s.apos.trType = TR_LINEAR_STOP;
		}
		else
		{
			ent->s.apos.trType = TR_NONLINEAR_STOP;
		}
		ent->s.apos.trDuration = duration;

		ent->s.apos.trTime = level.time;

		ent->reached = moveAndRotateCallback;
		trap_ICARUS_TaskIDSet( ent, TID_ANGLE_FACE, taskID );
	}
	else
	{
		//Setup the last bits of information
		ent->reached = moverCallback;
	}

	if ( ent->damage )
	{
		ent->blocked = Blocked_Mover;
	}

	trap_ICARUS_TaskIDSet( ent, TID_MOVE_NAV, taskID );
	// starting sound
	G_PlayDoorLoopSound( ent );
	G_PlayDoorSound( ent, BMS_START );	//??

	trap_LinkEntity( ent );
}

/*
=============
Q3_LerpAngles

Lerps the angles to the destination value
=============
*/
void Q3_Lerp2Angles( int taskID, int entID, vec3_t angles, float duration )
{
	gentity_t	*ent = &g_entities[entID];
	vec3_t		ang;
	int			i;

	if(!ent)
	{
		G_DebugPrint( WL_WARNING, "Q3_Lerp2Angles: invalid entID %d\n", entID);
		return;
	}
	
	if ( ent->client || Q_stricmp(ent->classname, "target_scriptrunner") == 0 )
	{
		G_DebugPrint( WL_ERROR, "Q3_Lerp2Angles: ent %d is NOT a mover!\n", entID);
		return;
	}

	//If we want an instant move, don't send 0...
	ent->s.apos.trDuration = (duration>0) ? duration : 1;

	for ( i = 0; i < 3; i++ )
	{
		ang [i] = AngleSubtract( angles[i], ent->r.currentAngles[i]);
		ent->s.apos.trDelta[i] = ( ang[i] / ( ent->s.apos.trDuration * 0.001f ) );
	}

	VectorCopy( ent->r.currentAngles, ent->s.apos.trBase );

	if ( ent->alt_fire )
	{
		ent->s.apos.trType = TR_LINEAR_STOP;
	}
	else
	{
		ent->s.apos.trType = TR_NONLINEAR_STOP;
	}

	ent->s.apos.trTime = level.time;
	
	trap_ICARUS_TaskIDSet( ent, TID_ANGLE_FACE, taskID );

	//ent->e_ReachedFunc = reachedF_NULL;
	ent->think = anglerCallback;
	ent->nextthink = level.time + duration;

	trap_LinkEntity( ent );
}

/*
=============
Q3_GetTag

Gets the value of a tag by the give name
=============
*/
int	Q3_GetTag( int entID, const char *name, int lookup, vec3_t info )
{
	gentity_t	*ent;
	int found = 0;

	VectorClear(info);
	if ( entID < 0 || entID >= MAX_GENTITIES || !name || !name[0] )
	{
		G_DebugPrint( WL_ERROR, "Q3_GetTag: invalid entity or tag name (ent %d)\n", entID );
		return 0;
	}
	ent = &g_entities[entID];

	switch ( lookup )
	{
	case TYPE_ORIGIN:
		found = TAG_GetOrigin( ent->ownername, name, info );
		break;

	case TYPE_ANGLES:
		found = TAG_GetAngles( ent->ownername, name, info );
		break;
	default:
		G_DebugPrint( WL_ERROR, "Q3_GetTag: invalid lookup %d for tag '%s' (ent %d)\n", lookup, name, entID );
		return 0;
	}

	if ( !found )
	{
		G_Printf( S_COLOR_YELLOW "WARNING: Missing reference tag '%s' (owner '%s', ent %d, lookup %d); script command rejected.\n",
			name, ent->ownername ? ent->ownername : "__WORLD__", entID, lookup );
	}
	return found;
}

//-----------------------------------------------

/*
============
Q3_Use

Uses an entity
============
*/
void Q3_Use( int entID, const char *target )
{
	gentity_t	*ent  = &g_entities[entID];
	char targetName[sizeof(((T_G_ICARUS_USE *)0)->target)];
	
	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_Use: invalid entID %d\n", entID);
		return;
	}

	if( !target || !target[0] )
	{
		G_DebugPrint( WL_WARNING, "Q3_Use: string is NULL!\n" );
		return;
	}

	/* A target can run ICARUS immediately. Nested VM callbacks reuse the
	 * shared argument buffer, so keep this use's name stable for the entire
	 * target fanout (including NPC spawners after a script runner). */
	Q_strncpyz(targetName, target, sizeof(targetName));
	G_UseTargets2(ent, ent, targetName);
}

/*
============
Q3_Kill
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: const char *name
============
*/
void Q3_Kill( int entID, const char *name )
{
	gentity_t	*ent = &g_entities[entID];
	gentity_t	*victim = NULL;
	int			o_health;

	if( !Q_stricmp( name, "self") )
	{
		victim = ent;
	}
	else if( !Q_stricmp( name, "enemy" ) )
	{
		victim = ent->enemy;
	}
	else
	{
		victim = G_Find (NULL, FOFS(targetname), (char *) name );
	}

	if ( !victim )
	{
		G_DebugPrint( WL_WARNING, "Q3_Kill: can't find %s\n", name);
		return;
	}

	//rww - I guess this would only apply to NPCs anyway. I'm not going to bother.
	//if ( victim == ent )
	//{//don't ICARUS_FreeEnt me, I'm in the middle of a script!  (FIXME: shouldn't ICARUS handle this internally?)
	//	victim->svFlags |= SVF_KILLED_SELF;
	//}

	o_health = victim->health;
	victim->health = 0;
	if ( victim->client )
	{
		victim->flags |= FL_NO_KNOCKBACK;
	}
	//G_SetEnemy(victim, ent);
	if( victim->die != NULL )	// check can be omitted
	{
		//GEntity_DieFunc( victim, NULL, NULL, o_health, MOD_UNKNOWN );
		victim->die(victim, victim, victim, o_health, MOD_UNKNOWN);
	}
}

/*
============
Q3_RemoveEnt
  Description	: 
  Return type	: void 
  Argument		: sharedEntity_t *victim
============
*/
//[SPPortComplete]
//[CoOp]
static void Q3_RemoveEnt( gentity_t *victim )
{
	if (!victim || !victim->inuse)
	{
		return;
	}

	/* Removal is not another death. Retired entities remain allocated until
	 * their deferred free, but must no longer accept damage callbacks. */
	victim->takedamage = qfalse;

	if( victim->client )
	{
		if ( victim->client->NPC_class == CLASS_VEHICLE )
		{//eject everyone out of a vehicle that's about to remove itself
			Vehicle_t *pVeh = victim->m_pVehicle;
			if ( pVeh && pVeh->m_pVehicleInfo )
			{
				pVeh->m_pVehicleInfo->EjectAll( pVeh );
			}
		}
		//ClientDisconnect(ent);
		victim->s.eFlags |= EF_NODRAW;
		//victim->svFlags &= ~SVF_NPC; //RAFIXME - impliment this flag?
		victim->s.eType = ET_INVISIBLE;
		victim->r.contents = 0;
		victim->health = 0;
		victim->targetname = NULL;

		if ( victim->NPC && victim->NPC->tempGoal != NULL )
		{
			G_FreeEntity( victim->NPC->tempGoal );
			victim->NPC->tempGoal = NULL;
		}
		if ( victim->client->ps.saberEntityNum != ENTITYNUM_NONE && victim->client->ps.saberEntityNum > 0 )
		{
			if ( g_entities[victim->client->ps.saberEntityNum].inuse )
			{
				G_FreeEntity( &g_entities[victim->client->ps.saberEntityNum] );
			}
			victim->client->ps.saberEntityNum = ENTITYNUM_NONE;
		}
		//Disappear in half a second
		victim->think = G_FreeEntity;
		victim->nextthink = level.time + 500;
		return;
	}
	else
	{
		victim->think = G_FreeEntity;
		victim->nextthink = level.time + 100;
	}
}


/* basejka method
void Q3_RemoveEnt( gentity_t *victim )
{
	if( victim->client )
	{
		if ( victim->s.eType != ET_NPC )
		{
			G_DebugPrint( WL_WARNING, "Q3_RemoveEnt: You can't remove clients in MP!\n" );
			//[CoOp]
			//I already know about this
			//assert(0); //can't remove clients in MP
			//[/CoOp]
		}
		else
		{//remove the NPC
			if ( victim->client->NPC_class == CLASS_VEHICLE )
			{//eject everyone out of a vehicle that's about to remove itself
				Vehicle_t *pVeh = victim->m_pVehicle;
				if ( pVeh && pVeh->m_pVehicleInfo )
				{
					pVeh->m_pVehicleInfo->EjectAll( pVeh );
				}
			}
			victim->think = G_FreeEntity;
			victim->nextthink = level.time + 100;
		}
		*//*
		//ClientDisconnect(ent);
		victim->s.eFlags |= EF_NODRAW;
		victim->s.eType = ET_INVISIBLE;
		victim->contents = 0;
		victim->health = 0;
		victim->targetname = NULL;

		if ( victim->NPC && victim->NPC->tempGoal != NULL )
		{
			G_FreeEntity( victim->NPC->tempGoal );
			victim->NPC->tempGoal = NULL;
		}
		if ( victim->client->ps.saberEntityNum != ENTITYNUM_NONE && victim->client->ps.saberEntityNum > 0 )
		{
			if ( g_entities[victim->client->ps.saberEntityNum].inuse )
			{
				G_FreeEntity( &g_entities[victim->client->ps.saberEntityNum] );
			}
			victim->client->ps.saberEntityNum = ENTITYNUM_NONE;
		}
		//Disappear in half a second
		victim->e_ThinkFunc = thinkF_G_FreeEntity;
		victim->nextthink = level.time + 500;
		return;
		*//*
	}
	else
	{
		victim->think = G_FreeEntity;
		victim->nextthink = level.time + 100;
	}
}
*/
//[/CoOp]
//[/SPPortComplete]


/*
============
Q3_Remove
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: const char *name
============
*/
void Q3_Remove( int entID, const char *name )
{
	gentity_t *ent = &g_entities[entID];
	gentity_t	*victim = NULL;

	if( !Q_stricmp( "self", name ) )
	{
		victim = ent;
		if ( !victim )
		{
			G_DebugPrint( WL_WARNING, "Q3_Remove: can't find %s\n", name );
			return;
		}
		Q3_RemoveEnt( victim );
	}
	else if( !Q_stricmp( "enemy", name ) )
	{
		victim = ent->enemy;
		if ( !victim )
		{
			G_DebugPrint( WL_WARNING, "Q3_Remove: can't find %s\n", name );
			return;
		}
		Q3_RemoveEnt( victim );
	}
	else
	{
		victim = G_Find( NULL, FOFS(targetname), (char *) name );
		if ( !victim )
		{
			G_DebugPrint( WL_WARNING, "Q3_Remove: can't find %s\n", name );
			return;
		}

		while ( victim )
		{
			Q3_RemoveEnt( victim );
			victim = G_Find( victim, FOFS(targetname), (char *) name );
		}
	}
}

/*
=================================================

  Get / Set Functions

=================================================
*/

/*
============
Q3_GetFloat
  Description	: 
  Return type	: int 
  Argument		:  int entID
  Argument		: int type
  Argument		: const char *name
  Argument		: float *value
============
*/
int Q3_GetFloat( int entID, int type, const char *name, float *value )
{
	if (entID < 0 || entID >= MAX_GENTITIES || !name || !value) return 0;
	gentity_t	*ent = &g_entities[entID];
	int toGet = 0;

	if ( !ent )
	{
		return 0;
	}

	toGet = GetIDForString( setTable, name );	//FIXME: May want to make a "getTable" as well
	//FIXME: I'm getting really sick of these huge switch statements!

	//NOTENOTE: return true if the value was correctly obtained
	switch ( toGet )
	{
	case SET_PARM1:
	case SET_PARM2:
	case SET_PARM3:
	case SET_PARM4:
	case SET_PARM5:
	case SET_PARM6:
	case SET_PARM7:
	case SET_PARM8:
	case SET_PARM9:
	case SET_PARM10:
	case SET_PARM11:
	case SET_PARM12:
	case SET_PARM13:
	case SET_PARM14:
	case SET_PARM15:
	case SET_PARM16:
		if (ent->parms == NULL)
		{
			G_DebugPrint( WL_ERROR, "GET_PARM: %s %s did not have any parms set!\n", ent->classname, ent->targetname );
			return 0;	// would prefer qfalse, but I'm fitting in with what's here <sigh>
		}
		*value = atof( ent->parms->parm[toGet - SET_PARM1] );
		break;
	
	case SET_COUNT:
		*value = ent->count;
		break;

	case SET_HEALTH:
		*value = ent->health;
		break;

	case SET_SKILL:
		*value = G_CampaignScriptSkill();
		break;
	case SET_XVELOCITY://## %f="0.0" # Velocity along X axis
		if ( ent->client == NULL )
		{
			G_DebugPrint( WL_WARNING, "Q3_GetFloat: SET_XVELOCITY, %s not a client\n", ent->targetname );
			return 0;
		}
		*value = ent->client->ps.velocity[0];
		break;

	case SET_YVELOCITY://## %f="0.0" # Velocity along Y axis
		if ( ent->client == NULL )
		{
			G_DebugPrint( WL_WARNING, "Q3_GetFloat: SET_YVELOCITY, %s not a client\n", ent->targetname );
			return 0;
		}
		*value = ent->client->ps.velocity[1];
		break;

	case SET_ZVELOCITY://## %f="0.0" # Velocity along Z axis
		if ( ent->client == NULL )
		{
			G_DebugPrint( WL_WARNING, "Q3_GetFloat: SET_ZVELOCITY, %s not a client\n", ent->targetname );
			return 0;
		}
		*value = ent->client->ps.velocity[2];
		break;

	case SET_Z_OFFSET:
		*value = ent->r.currentOrigin[2] - ent->s.origin[2];
		break;

	case SET_DPITCH:
		*value = ent->NPC ? ent->NPC->desiredPitch : (ent->client ? ent->client->ps.viewangles[PITCH] : ent->r.currentAngles[PITCH]);
		break;

	case SET_DYAW:
		*value = ent->NPC ? ent->NPC->desiredYaw : (ent->client ? ent->client->ps.viewangles[YAW] : ent->r.currentAngles[YAW]);
		break;

	case SET_WIDTH://## %f="0.0" # Width of NPC bounding box
		*value = ent->r.mins[0];
		break;
	case SET_TIMESCALE://## %f="0.0" # Speed-up slow down game (0 - 1.0)
		return 0;
		break;
	case SET_CAMERA_GROUP_Z_OFS:
		*value = client_camera.cameraGroupZOfs;
		break;
	case SET_VISRANGE:
		*value = ent->NPC ? ent->NPC->stats.visrange : 0;
		break;
	case SET_EARSHOT:
		*value = ent->NPC ? ent->NPC->stats.earshot : 0;
		break;
	case SET_VIGILANCE:
		*value = ent->NPC ? ent->NPC->stats.vigilance : 0;
		break;
	case SET_GRAVITY://## %f="0.0" # Change this ent's gravity - 800 default
		*value = g_gravity.value;
		break;

	case SET_FACEEYESCLOSED:
	case SET_FACEEYESOPENED:
	case SET_FACEAUX:		//## %f="0.0" # Set face to Aux expression for number of seconds
	case SET_FACEBLINK:		//## %f="0.0" # Set face to Blink expression for number of seconds
	case SET_FACEBLINKFROWN:	//## %f="0.0" # Set face to Blinkfrown expression for number of seconds
	case SET_FACEFROWN:		//## %f="0.0" # Set face to Frown expression for number of seconds
	case SET_FACENORMAL:		//## %f="0.0" # Set face to Normal expression for number of seconds
		G_DebugPrint( WL_WARNING, "Q3_GetFloat: SET_FACE___ not implemented\n" );
		return 0;
		break;
	case SET_WAIT:		//## %f="0.0" # Change an entity's wait field
		*value = ent->wait;
		break;
	case SET_FOLLOWDIST:
		*value = ent->NPC ? ent->NPC->followDist : 0;
		break;
	case SET_ANIM_HOLDTIME_LOWER://## %d="0" # Hold lower anim for number of milliseconds
		if ( ent->client == NULL )
		{
			G_DebugPrint( WL_WARNING, "Q3_GetFloat: SET_ANIM_HOLDTIME_LOWER, %s not a client\n", ent->targetname );
			return 0;
		}
		*value = ent->client->ps.legsTimer;
		break;
	case SET_ANIM_HOLDTIME_UPPER://## %d="0" # Hold upper anim for number of milliseconds
		if ( ent->client == NULL )
		{
			G_DebugPrint( WL_WARNING, "Q3_GetFloat: SET_ANIM_HOLDTIME_UPPER, %s not a client\n", ent->targetname );
			return 0;
		}
		*value = ent->client->ps.torsoTimer;
		break;
	case SET_ANIM_HOLDTIME_BOTH:
		*value = ent->client ? (ent->client->ps.legsTimer > ent->client->ps.torsoTimer ? ent->client->ps.legsTimer : ent->client->ps.torsoTimer) : 0;
		break;
	case SET_ARMOR://## %d="0" # Change armor
		if ( ent->client == NULL )
		{
			G_DebugPrint( WL_WARNING, "Q3_GetFloat: SET_ARMOR, %s not a client\n", ent->targetname );
			return 0;
		}
		*value = ent->client->ps.stats[STAT_ARMOR];
		break;
	case SET_WALKSPEED:
		*value = ent->NPC ? ent->NPC->stats.walkSpeed : 0;
		break;
	case SET_RUNSPEED:
		*value = ent->NPC ? ent->NPC->stats.runSpeed : 0;
		break;
	case SET_YAWSPEED:
		*value = ent->NPC ? ent->NPC->stats.yawSpeed : 0;
		break;
	case SET_AGGRESSION:
		*value = ent->NPC ? ent->NPC->stats.aggression : 0;
		break;
	case SET_AIM:
		*value = ent->NPC ? ent->NPC->stats.aim : 0;
		break;
	case SET_FRICTION://## %d="0" # Change ent's friction - 6 default
		return 0;
		break;
	case SET_SHOOTDIST:
		*value = ent->NPC ? ent->NPC->stats.shootDistance : 0;
		break;
	case SET_HFOV:
		*value = ent->NPC ? ent->NPC->stats.hfov : 0;
		break;
	case SET_VFOV:
		*value = ent->NPC ? ent->NPC->stats.vfov : 0;
		break;
	case SET_DELAYSCRIPTTIME:
		*value = ent->delayScriptTime;
		break;
	case SET_FORWARDMOVE:
		*value = ent->client ? ent->client->forced_forwardmove : 0;
		break;
	case SET_RIGHTMOVE:
		*value = ent->client ? ent->client->forced_rightmove : 0;
		break;
	case SET_STARTFRAME:	//## %d="0" # frame to start animation sequence on
		//[CoOp]
		*value = (ent->startFrame);
		//return 0;
		//[/CoOp]
		break;
	case SET_ENDFRAME:	//## %d="0" # frame to end animation sequence on
		//[CoOp]
		*value = (ent->endFrame);
		//return 0;
		//[/CoOp]
		break;
	case SET_ANIMFRAME:	//## %d="0" # of current frame
		//[CoOp]
		*value = (ent->s.frame);
		//return 0;
		//[/CoOp]
		break;

	case SET_SHOT_SPACING:
		*value = ent->NPC ? ent->NPC->burstSpacing : 0;
		break;
	case SET_MISSIONSTATUSTIME:
		*value = G_CampaignMissionStatusRemaining();
		break;
	case SET_IGNOREPAIN://## %t="BOOL_TYPES" # Do not react to pain
		//[CoOp]
		if ( ent->NPC == NULL )
		{
			G_DebugPrint( WL_WARNING, "GetFloat: SET_IGNOREPAIN, %s not an NPC\n", ent->targetname );
			return qfalse;
		}
		*value = ent->NPC->ignorePain;

		//return 0;
		//[/CoOp]
		break;
	case SET_IGNOREENEMIES:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_IGNORE_ENEMIES) : 0;
		break;
	case SET_IGNOREALERTS:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_IGNORE_ALERTS) : 0;
		break;
	case SET_DONTSHOOT:
		*value = !!(ent->flags & FL_DONT_SHOOT);
		break;
	case SET_NOTARGET://## %t="BOOL_TYPES" # Others won't pick you as enemy
		*value = (ent->flags&FL_NOTARGET);
		break;
	case SET_DONTFIRE:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_DONT_FIRE) : 0;
		break;
	case SET_LOCKED_ENEMY:
		*value = ent->NPC ? !!(ent->NPC->aiFlags & NPCAI_LOCKEDENEMY) : 0;
		break;
	case SET_CROUCHED:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_CROUCHED) : 0;
		break;
	case SET_WALKING:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_WALKING) : 0;
		break;
	case SET_RUNNING:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_RUNNING) : 0;
		break;
	case SET_CHASE_ENEMIES:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_CHASE_ENEMIES) : 0;
		break;
	case SET_LOOK_FOR_ENEMIES:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_LOOK_FOR_ENEMIES) : 0;
		break;
	case SET_FACE_MOVE_DIR:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_FACE_MOVE_DIR) : 0;
		break;
	case SET_FORCED_MARCH://## %t="BOOL_TYPES" # Force NPC to move at runSpeed
		return 0;
		break;
	case SET_UNDYING://## %t="BOOL_TYPES" # Can take damage down to 1 but not die
		//[CoOp]
		*value = (ent->flags&FL_UNDYING);
		//return 0;
		//[CoOp]
		break;
	case SET_NOAVOID://## %t="BOOL_TYPES" # Will not avoid other NPCs or architecture
		return 0;
		break;

	case SET_SOLID://## %t="BOOL_TYPES" # Make yourself notsolid or solid
		*value = ent->r.contents;
		break;
	case SET_PLAYER_USABLE://## %t="BOOL_TYPES" # Can be activateby the player's "use" button
		*value = (ent->r.svFlags&SVF_PLAYER_USABLE);
		break;
	case SET_LOOP_ANIM:
		*value = ent->loopAnim;
		break;
	case SET_INTERFACE:
		*value = scriptInterface;
		break;
	case SET_SHIELDS:
		*value = ent->NPC && (ent->NPC->aiFlags & NPCAI_SHIELDS) != 0;
		break;
	case SET_SABERACTIVE:
		// Taspir's authored choice waits for this actor to put the saber away.
		// One remaining blade (holstered == 1) is still an active saber.
		*value = ent->client && ent->client->ps.weapon == WP_SABER &&
			ent->client->ps.saberHolstered < 2;
		return ent->client != NULL;
	case SET_FORCE_PROTECT:
		// Query the running power, not whether the actor knows or owns it.
		*value = ent->client && (ent->client->ps.fd.forcePowersActive & (1 << FP_PROTECT)) != 0;
		return ent->client != NULL;
	case SET_INVISIBLE://## %t="BOOL_TYPES" # Makes an NPC not solid and not visible
		*value = (ent->s.eFlags&EF_NODRAW);
		break;
	case SET_VAMPIRE:
		*value = ent->client && ent->client->ps.customRGBA[3] == 80;
		break;
	case SET_FORCE_INVINCIBLE:
		*value = ent->client && (ent->client->ps.eFlags & EF_INVULNERABLE) != 0;
		break;
	case SET_GREET_ALLIES:
		*value = ent->NPC && (ent->NPC->aiFlags & NPCAI_GREET_ALLIES) != 0;
		break;
	case SET_VIDEO_FADE_IN://## %t="BOOL_TYPES" # Makes video playback fade in
		G_DebugPrint( WL_WARNING, "Q3_GetFloat: SET_VIDEO_FADE_IN not implemented\n" );
		return 0;
		break;
	case SET_VIDEO_FADE_OUT://## %t="BOOL_TYPES" # Makes video playback fade out
		G_DebugPrint( WL_WARNING, "Q3_GetFloat: SET_VIDEO_FADE_OUT not implemented\n" );
		return 0;
		break;
	case SET_PLAYER_LOCKED://## %t="BOOL_TYPES" # Makes it so player cannot move
		//[CoOp]
		*value = player_locked;
		//return 0;
		//[/CoOp]
		break;
	case SET_LOCK_PLAYER_WEAPONS:
		*value = ent->client ? ent->client->scriptWeaponsLocked : 0;
		break;
	case SET_NO_IMPACT_DAMAGE://## %t="BOOL_TYPES" # Makes it so player cannot take impact damage
		//[CoOp]
		*value = (ent->flags&FL_NO_IMPACT_DMG);
		//return 0;
		//[/CoOp]
		break;
	case SET_NO_KNOCKBACK://## %t="BOOL_TYPES" # Stops this ent from taking knockback from weapons
		*value = (ent->flags&FL_NO_KNOCKBACK);
		break;
	case SET_ALT_FIRE:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_ALT_FIRE) : 0;
		break;
	case SET_NO_RESPONSE:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_NO_RESPONSE) : 0;
		break;
	case SET_INVINCIBLE://## %t="BOOL_TYPES" # Completely unkillable
		*value = (ent->flags&FL_GODMODE);
		break;
	case SET_MISSIONSTATUSACTIVE:
		*value = G_CampaignMissionStatusActive();
		break;
	case SET_NO_COMBAT_TALK:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_NO_COMBAT_TALK) : 0;
		break;
	case SET_NO_ALERT_TALK:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_NO_ALERT_TALK) : 0;
		break;
	case SET_USE_CP_NEAREST:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_USE_CP_NEAREST) : 0;
		break;
	case SET_DISMEMBERABLE:
		*value = Q3_ScriptDismemberable(ent);
		break;
	case SET_NO_FORCE:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_NO_FORCE) : 0;
		break;
	case SET_NO_ACROBATICS:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_NO_ACROBATICS) : 0;
		break;
	case SET_USE_SUBTITLES:
		*value = ent->NPC ? !!(ent->NPC->scriptFlags & SCF_USE_SUBTITLES) : 0;
		break;
	case SET_NO_FALLTODEATH:
		*value = ent->noFallDamage;
		break;
	case SET_MORELIGHT:
		*value = scriptActors[entID].light;
		break;
	case SET_TREASONED://## %t="BOOL_TYPES" # Player has turned on his own- scripts will stop: NPCs will turn on him and level changes load the brig
		return 0;
		break;
	case SET_DISABLE_SHADER_ANIM:
		*value = !!(ent->s.eFlags & EF_DISABLE_SHADER_ANIM);
		break;
	case SET_SHADER_ANIM:
		*value = !!(ent->s.eFlags & EF_SHADER_ANIM);
		break;
	case SET_OBJECTIVE_LIGHTSIDE:
		*value = G_CampaignLightSide();
		break;
	case SET_DISTSQRD_TO_PLAYER:
		{ gentity_t *player = G_CampaignPlayer(); if (!player) return 0; *value = DistanceSquared(ent->r.currentOrigin, player->r.currentOrigin); }
		break;
	case SET_NO_ANGLES: *value = scriptActors[entID].noAngles; break;
	case SET_COLLIDABLE_ROFFS: *value = g_bCollidableRoffs; break;
	default:
		//[CoOp]
		//fixing all the varibledeclared stuff
		return GetFloatDeclaredVariable( name, value );

		/*
		if ( trap_ICARUS_VariableDeclared( name ) != VTYPE_FLOAT )
			return 0;

		return trap_ICARUS_GetFloatVariable( name, value );
		*/
		//[CoOp]
	}

	return 1;
}


/*
============
Q3_GetVector
  Description	: 
  Return type	: int 
  Argument		:  int entID
  Argument		: int type
  Argument		: const char *name
  Argument		: vec3_t value
============
*/
int Q3_GetVector( int entID, int type, const char *name, vec3_t value )
{
	if (entID < 0 || entID >= MAX_GENTITIES || !name || !value) return 0;
	gentity_t	*ent = &g_entities[entID];
	int toGet = 0;
	if ( !ent )
	{
		return 0;
	}

	toGet = GetIDForString( setTable, name );	//FIXME: May want to make a "getTable" as well
	//FIXME: I'm getting really sick of these huge switch statements!

	//NOTENOTE: return true if the value was correctly obtained
	switch ( toGet )
	{
	case SET_PARM1:
	case SET_PARM2:
	case SET_PARM3:
	case SET_PARM4:
	case SET_PARM5:
	case SET_PARM6:
	case SET_PARM7:
	case SET_PARM8:
	case SET_PARM9:
	case SET_PARM10:
	case SET_PARM11:
	case SET_PARM12:
	case SET_PARM13:
	case SET_PARM14:
	case SET_PARM15:
	case SET_PARM16:
		if (!ent->parms) return 0;
		if (sscanf(ent->parms->parm[toGet - SET_PARM1], "%f %f %f", &value[0], &value[1], &value[2]) != 3) {
			G_DebugPrint(WL_WARNING, "Q3_GetVector: Failed to read 3 float values for %s\n", name);
			return 0;
		}
		break;

	case SET_ORIGIN:
		VectorCopy(ent->r.currentOrigin, value);
		break;

	case SET_ANGLES:
		VectorCopy(ent->r.currentAngles, value);
		break;
	
	case SET_TELEPORT_DEST://## %v="0.0 0.0 0.0" # Set origin here as soon as the area is clear
		G_DebugPrint( WL_WARNING, "Q3_GetVector: SET_TELEPORT_DEST not implemented\n" );
		return 0;
		break;

	default:

		//[CoOp]
		//fixing all the varibledeclared stuff
		return GetVectorDeclaredVariable( name, value );

		/*
		if ( trap_ICARUS_VariableDeclared( name ) != VTYPE_VECTOR )
			return 0;

		return trap_ICARUS_GetVectorVariable( name, value );
		*/
		//[/CoOp]
	}

	return 1;
}

/*
============
Q3_GetString
  Description	: 
  Return type	: int 
  Argument		:  int entID
  Argument		: int type
  Argument		: const char *name
  Argument		: char **value
============
*/
//[CoOp]
char *G_GetLocationForEnt(gentity_t *self);
static qboolean Q3_AtNamedLocation(gentity_t *self, const char *name);
//[/CoOp]
int Q3_GetString( int entID, int type, const char *name, char **value )
{
	if (entID < 0 || entID >= MAX_GENTITIES || !name || !value) return 0;
	gentity_t	*ent = &g_entities[entID];
	int toGet = 0;
	if ( !ent )
	{
		return 0;
	}

	toGet = GetIDForString( setTable, name );	//FIXME: May want to make a "getTable" as well

	switch ( toGet )
	{
	case SET_ANIM_BOTH:
		*value = (char *) Q3_GetAnimBoth( ent );

		if ( !value || !value[0] )
			return 0;

		break;

	case SET_PARM1:
	case SET_PARM2:
	case SET_PARM3:
	case SET_PARM4:
	case SET_PARM5:
	case SET_PARM6:
	case SET_PARM7:
	case SET_PARM8:
	case SET_PARM9:
	case SET_PARM10:
	case SET_PARM11:
	case SET_PARM12:
	case SET_PARM13:
	case SET_PARM14:
	case SET_PARM15:
	case SET_PARM16:
		if ( ent->parms )
		{
			*value = (char *) ent->parms->parm[toGet - SET_PARM1];
		}
		else
		{
			G_DebugPrint( WL_WARNING, "Q3_GetString: invalid ent %s has no parms!\n", ent->targetname );
			return 0;
		}
		break;

	case SET_TARGET:
		*value = (char *) ent->target;
		break;

	case SET_LOCATION:
		//[CoOp]
		*value = G_GetLocationForEnt(ent);
		if ( !value || !value[0] )
		{
			return qfalse;
		}
		//return 0;
		//[/CoOp]
		break;

	//# #sep Scripts and other file paths
	case SET_SPAWNSCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script to run when spawned //0 - do not change these, these are equal to BSET_SPAWN, etc
		*value = ent->behaviorSet[BSET_SPAWN];
		break;
	case SET_USESCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script to run when used
		*value = ent->behaviorSet[BSET_USE];
		break;
	case SET_AWAKESCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script to run when startled
		*value = ent->behaviorSet[BSET_AWAKE];
		break;
	case SET_ANGERSCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script run when find an enemy for the first time
		*value = ent->behaviorSet[BSET_ANGER];
		break;
	case SET_ATTACKSCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script to run when you shoot
		*value = ent->behaviorSet[BSET_ATTACK];
		break;
	case SET_VICTORYSCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script to run when killed someone
		*value = ent->behaviorSet[BSET_VICTORY];
		break;
	case SET_LOSTENEMYSCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script to run when you can't find your enemy
		*value = ent->behaviorSet[BSET_LOSTENEMY];
		break;
	case SET_PAINSCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script to run when hit
		*value = ent->behaviorSet[BSET_PAIN];
		break;
	case SET_FLEESCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script to run when hit and low health
		*value = ent->behaviorSet[BSET_FLEE];
		break;
	case SET_DEATHSCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script to run when killed
		*value = ent->behaviorSet[BSET_DEATH];
		break;
	case SET_DELAYEDSCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script to run after a delay
		*value = ent->behaviorSet[BSET_DELAYED];
		break;
	case SET_BLOCKEDSCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script to run when blocked by teammate
		*value = ent->behaviorSet[BSET_BLOCKED];
		break;
	case SET_FFIRESCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script to run when player has shot own team repeatedly
		*value = ent->behaviorSet[BSET_FFIRE];
		break;
	case SET_FFDEATHSCRIPT://## %s="NULL" !!"W:\game\base\scripts\!!#*.txt" # Script to run when player kills a teammate
		*value = ent->behaviorSet[BSET_FFDEATH];
		break;

	//# #sep Standard strings
	case SET_ENEMY://## %s="NULL" # Set enemy by targetname
		return 0;
		break;
	case SET_LEADER://## %s="NULL" # Set for BS_FOLLOW_LEADER
//[CoOp]
//[SuperDindon]
		if (!ent->client)
			return 0;

		if (!ent->client->leader)
			return 0;

		*value = ent->client->leader->targetname;
		//return 0;
//[/CoOp]
//[/SuperDindon]
		break;
	case SET_CAPTURE://## %s="NULL" # Set captureGoal by targetname
		return 0;
		break;

	case SET_TARGETNAME://## %s="NULL" # Set/change your targetname
		*value = ent->targetname;
		break;
	case SET_PAINTARGET://## %s="NULL" # Set/change what to use when hit
		return 0;
		break;
	case SET_CAMERA_GROUP://## %s="NULL" # all ents with this cameraGroup will be focused on
		return 0;
		break;
	case SET_CAMERA_GROUP_TAG://## %s="NULL" # all ents with this cameraGroup will be focused on
		return 0;
		break;
	case SET_LOOK_TARGET://## %s="NULL" # object for NPC to look at
		//[CoOp]
		if ( ent->client == NULL )
		{
			G_DebugPrint( WL_WARNING, "GetString: SET_LOOK_TARGET, %s not a client\n", ent->targetname );
			return qfalse;
		}
		else
		{
			int number = ent->client->renderInfo.lookTarget;
			gentity_t *lookTarg = number >= 0 && number < ENTITYNUM_WORLD ? &g_entities[number] : NULL;
			if (lookTarg && lookTarg->inuse)
			{
				*value = lookTarg->targetname;
			}
			else return qfalse;
		}
		break;
		//G_DebugPrint( WL_WARNING, "Q3_GetString: SET_LOOK_TARGET, NOT SUPPORTED IN MULTIPLAYER\n" );
		//[/CoOp]
		break;
	case SET_TARGET2://## %s="NULL" # Set/change your target2: on NPC's: this fires when they're knocked out by the red hypo
		return 0;
		break;

	case SET_REMOVE_TARGET://## %s="NULL" # Target that is fired when someone completes the BS_REMOVE behaviorState
		return 0;
		break;
	case SET_WEAPON:
		return 0;
		break;

	case SET_ITEM:
		return 0;
		break;
	case SET_MUSIC_STATE:
		return 0;
		break;
	//The below cannot be gotten
	case SET_NAVGOAL://## %s="NULL" # *Move to this navgoal then continue script
//[CoOp]
//[SuperDindon]
		if (!ent->NPC)
			return 0;

		if (!ent->NPC->goalEntity)
			return 0;

		if (!ent->NPC->goalEntity->targetname)
			return 0;

		if (!ent->NPC->goalEntity->targetname[0])
			return 0;

		*value = ent->NPC->goalEntity->targetname;
		//G_DebugPrint( WL_WARNING, "Q3_GetString: SET_NAVGOAL not implemented\n" );
		//return 0;
//[/CoOp]
//[/SuperDindon]
		break;
	case SET_VIEWTARGET://## %s="NULL" # Set angles toward ent by targetname
		G_DebugPrint( WL_WARNING, "Q3_GetString: SET_VIEWTARGET not implemented\n" );
		return 0;
		break;
	case SET_WATCHTARGET://## %s="NULL" # Set angles toward ent by targetname
		return 0;
		break;
	case SET_VIEWENTITY:
		G_DebugPrint( WL_WARNING, "Q3_GetString: SET_VIEWENTITY not implemented\n" );
		return 0;
		break;
	case SET_CAPTIONTEXTCOLOR:	//## %s=""  # Color of text RED:WHITE:BLUE: YELLOW
		G_DebugPrint( WL_WARNING, "Q3_GetString: SET_CAPTIONTEXTCOLOR not implemented\n" );
		return 0;
		break;
	case SET_CENTERTEXTCOLOR:	//## %s=""  # Color of text RED:WHITE:BLUE: YELLOW
		G_DebugPrint( WL_WARNING, "Q3_GetString: SET_CENTERTEXTCOLOR not implemented\n" );
		return 0;
		break;
	case SET_SCROLLTEXTCOLOR:	//## %s=""  # Color of text RED:WHITE:BLUE: YELLOW
		G_DebugPrint( WL_WARNING, "Q3_GetString: SET_SCROLLTEXTCOLOR not implemented\n" );
		return 0;
		break;
	case SET_COPY_ORIGIN://## %s="targetname"  # Copy the origin of the ent with targetname to your origin
		G_DebugPrint( WL_WARNING, "Q3_GetString: SET_COPY_ORIGIN not implemented\n" );
		return 0;
		break;
	case SET_DEFEND_TARGET://## %s="targetname"  # This NPC will attack the target NPC's enemies
		G_DebugPrint( WL_WARNING, "Q3_GetString: SET_COPY_ORIGIN not implemented\n" );
		return 0;
		break;
	case SET_VIDEO_PLAY://## %s="filename" !!"W:\game\base\video\!!#*.roq" # Play a Video (inGame)
		G_DebugPrint( WL_WARNING, "Q3_GetString: SET_VIDEO_PLAY not implemented\n" );
		return 0;
		break;
	case SET_LOADGAME://## %s="exitholodeck" # Load the savegame that was auto-saved when you started the holodeck
		G_DebugPrint( WL_WARNING, "Q3_GetString: SET_LOADGAME not implemented\n" );
		return 0;
		break;
	case SET_LOCKYAW://## %s="off"  # Lock legs to a certain yaw angle (or "off" or "auto" uses current)
		G_DebugPrint( WL_WARNING, "Q3_GetString: SET_LOCKYAW not implemented\n" );
		return 0;
		break;
	case SET_SCROLLTEXT:	//## %s="" # key of text string to print
		G_DebugPrint( WL_WARNING, "Q3_GetString: SET_SCROLLTEXT not implemented\n" );
		return 0;
		break;
	case SET_LCARSTEXT:	//## %s="" # key of text string to print in LCARS frame
		G_DebugPrint( WL_WARNING, "Q3_GetString: SET_LCARSTEXT not implemented\n" );
		return 0;
		break;

	case SET_FULLNAME://## %s="NULL" # Set/change your targetname
		*value = ent->fullName;
		break;
	default:

		//[CoOp]
		//fixing all the varibledeclared stuff
		return GetStringDeclaredVariable( name, value );

		/*
		if ( trap_ICARUS_VariableDeclared( name ) != VTYPE_STRING )
			return 0;

		return trap_ICARUS_GetStringVariable( name, (const char *) *value );
		*/
		//[/CoOp]
	}

	return 1;
}

/*
============
MoveOwner
  Description	: 
  Return type	: void 
  Argument		: sharedEntity_t *self
============
*/
// A scripted relocation is not ordinary motion. In particular a rancor
// revealed from a lower lift must not recover to its old underground origin.
void UpdatePlayerCameraOrigin(gentity_t *ent, vec3_t origin);
static void Q3_SetScriptedOrigin(gentity_t *ent, vec3_t org)
{
	G_SetOrigin(ent, org);
	// The cinematic camera temporarily owns the live player origin. Preserve
	// authored teleports (including deferred destinations) in its return state.
	if (ent->client && !ent->NPC && ent->s.number < MAX_CLIENTS)
	{
		if (in_camera) UpdatePlayerCameraOrigin(ent, org);
		ent->client->ps.fd.forceJumpZStart = org[2];
	}
	if (ent->client && ent->NPC && BG_IsCooperativeGametype(g_gametype.integer))
	{
		// Never recover across a scripted relocation. Keep native flight and
		// the motion of other scripted NPCs unchanged.
		VectorClear(ent->NPC->lastClearOrigin);
		if (ent->client->NPC_class == CLASS_RANCOR)
		{
			VectorClear(ent->client->ps.velocity);
			VectorClear(ent->client->ps.moveDir);
			ent->client->ps.groundEntityNum = ent->s.groundEntityNum = ENTITYNUM_NONE;
			ent->client->ps.fd.forceJumpZStart = org[2];
			ent->client->ps.eFlags ^= EF_TELEPORT_BIT;
		}
	}
}

qboolean SpotWouldTelefrag2( gentity_t *mover, vec3_t dest );
void MoveOwner( gentity_t *self )
{
	gentity_t *owner = &g_entities[self->r.ownerNum];

	self->nextthink = level.time + FRAMETIME;
	self->think = G_FreeEntity;

	if ( !owner || !owner->inuse )
	{
		return;
	}

	if ( SpotWouldTelefrag2( owner, self->r.currentOrigin ) )
	{
		self->think = MoveOwner;
	}
	else
	{
		Q3_SetScriptedOrigin( owner, self->r.currentOrigin );
		trap_LinkEntity(owner);
		trap_ICARUS_TaskIDComplete( owner, TID_MOVE_NAV );
	}
}

/*
=============
Q3_SetTeleportDest

Copies passed origin to ent running script once there is nothing there blocking the spot
=============
*/
static qboolean Q3_SetTeleportDest( int entID, vec3_t org )
{
	gentity_t	*teleEnt = &g_entities[entID];

	if ( teleEnt )
	{
		if ( SpotWouldTelefrag2( teleEnt, org ) )
		{
			gentity_t *teleporter = G_Spawn();

			G_SetOrigin( teleporter, org );
			teleporter->r.ownerNum = teleEnt->s.number;

			teleporter->think = MoveOwner;
			teleporter->nextthink = level.time + FRAMETIME;
			
			return qfalse;
		}
		else
		{
			Q3_SetScriptedOrigin( teleEnt, org );
			trap_LinkEntity(teleEnt);
		}
	}

	return qtrue;
}

/*
=============
Q3_SetOrigin

Sets the origin of an entity directly
=============
*/
static void Q3_SetOrigin( int entID, vec3_t origin )
{
	gentity_t	*ent = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetOrigin: bad ent %d\n", entID);
		return;
	}

	trap_UnlinkEntity (ent);

	if (ent->client && ent->NPC && BG_IsCooperativeGametype(g_gametype.integer) &&
		ent->client->NPC_class == CLASS_RANCOR)
	{
		vec3_t adjusted;
		VectorCopy(origin, adjusted);
		adjusted[2] += 1.0f;
		Q3_SetScriptedOrigin(ent, adjusted);
	}
	else if(ent->client)
	{
		VectorCopy(origin, ent->client->ps.origin);
		VectorCopy(origin, ent->r.currentOrigin);
		ent->client->ps.origin[2] += 1;
		if (!ent->NPC && ent->s.number < MAX_CLIENTS)
		{
			// SET_COPY_ORIGIN uses this path, not the SET_ORIGIN dispatcher.
			// Keep all live position representations and the camera return in sync.
			Q3_SetScriptedOrigin(ent, ent->client->ps.origin);
		}

		VectorClear (ent->client->ps.velocity);
		ent->client->ps.pm_time = 160;		// hold time
		ent->client->ps.pm_flags |= PMF_TIME_KNOCKBACK;
		
		ent->client->ps.eFlags ^= EF_TELEPORT_BIT;

//		G_KillBox (ent);
	}
	else
	{
		G_SetOrigin( ent, origin );
	}

	trap_LinkEntity( ent );
}

/*
=============
Q3_SetCopyOrigin

Copies origin of found ent into ent running script
=============`
*/
static void Q3_SetAngles( int entID, vec3_t angles );
static void Q3_SetCopyOrigin( int entID, const char *name )
{
	gentity_t	*found = G_Find( NULL, FOFS(targetname), (char *) name);

	if(found)
	{
		Q3_SetOrigin( entID, found->r.currentOrigin );
		Q3_SetAngles( entID, found->s.angles );
	}
	else
	{
		G_DebugPrint( WL_WARNING, "Q3_SetCopyOrigin: ent %s not found!\n", name);
	}
}

/*
=============
Q3_SetVelocity

Set the velocity of an entity directly
=============
*/
static void Q3_SetVelocity( int entID, int axis, float speed )
{
	gentity_t	*found = &g_entities[entID];
	//FIXME: Not supported
	if(!found)
	{
		G_DebugPrint( WL_WARNING, "Q3_SetVelocity invalid entID %d\n", entID);
		return;
	}

	if(!found->client)
	{
		G_DebugPrint( WL_WARNING, "Q3_SetVelocity: not a client %d\n", entID);
		return;
	}

	//FIXME: add or set?
	found->client->ps.velocity[axis] += speed;

	found->client->ps.pm_time = 500;
	found->client->ps.pm_flags |= PMF_TIME_KNOCKBACK;
}

/*
=============
Q3_SetAngles

Sets the angles of an entity directly
=============
*/
//[SPPortComplete]
//[CoOp]
void UpdatePlayerCameraAngle(gentity_t * ent, vec3_t newAngle);
static qboolean Q3_SetDYaw( int entID, float data );
//[/CoOp]
static void Q3_SetAngles( int entID, vec3_t angles )
{
	gentity_t	*ent = &g_entities[entID];


	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetAngles: bad ent %d\n", entID);
		return;
	}

	if (ent->client)
	{
		SetClientViewAngle( ent, angles );
		//[CoOp]
		if(in_camera && ent->s.number < MAX_CLIENTS)
		{//the players are currently in a cutscene.  This means that we need to change the player's stored origin.
			UpdatePlayerCameraAngle(ent, angles);
		}

		//SP Code
		if ( ent->NPC )
		{
			Q3_SetDYaw( entID, angles[YAW] );
		}
		//[/CoOp]
	}
	else
	{
		VectorCopy( angles, ent->s.angles );
		//[CoOp]
		//SP Code
		VectorCopy( angles, ent->s.apos.trBase );
		VectorCopy( angles, ent->r.currentAngles );
		//[/CoOp]
	}
	trap_LinkEntity( ent );
}

//[CoOp]
//[SPPortComplete]
/*
============
Q3_SetAdjustAreaPortals
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: qboolean adjust
============
*/
static void Q3_SetAdjustAreaPortals( int entID, qboolean adjust )
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetAdjustAreaPortals: invalid entID %d\n", entID);
		return;
	}

	trap_AdjustAreaPortalState( ent, adjust );
}

/*
============
Q3_SetDmgByHeavyWeapOnly
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: qboolean dmg
============
*/
static void Q3_SetDmgByHeavyWeapOnly( int entID, qboolean dmg )
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetDmgByHeavyWeapOnly: invalid entID %d\n", entID);
		return;
	}
	
	ent->flags = (dmg) ? (ent->flags|FL_DMG_BY_HEAVY_WEAP_ONLY) : (ent->flags&~FL_DMG_BY_HEAVY_WEAP_ONLY);
}

/*
============
Q3_SetShielded
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: qboolean dmg
============
*/
static void Q3_SetShielded( int entID, qboolean dmg )
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetShielded: invalid entID %d\n", entID);
		return;
	}
	
	ent->flags = (dmg) ? (ent->flags|FL_SHIELDED) : (ent->flags&~FL_SHIELDED);
}

/*
============
Q3_SetNoGroups
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: qboolean noGroups
============
*/
static void Q3_SetNoGroups( int entID, qboolean noGroups )
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetNoGroups: invalid entID %d\n", entID);
		return;
	}

	if ( !ent->NPC )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetNoGroups: ent %s is not an NPC!\n", ent->targetname );
		return;
	}
	
	ent->NPC->scriptFlags = noGroups ? (ent->NPC->scriptFlags|SCF_NO_GROUPS) : (ent->NPC->scriptFlags&~SCF_NO_GROUPS);
}
//[/SPPortComplete]
//[/CoOp]

/*
=============
Q3_Lerp2Origin

Lerps the origin to the destination value
=============
*/
void Q3_Lerp2Origin( int taskID, int entID, vec3_t origin, float duration )
{
	gentity_t	*ent = &g_entities[entID];
	moverState_t moverState;

	if(!ent)
	{
		G_DebugPrint( WL_WARNING, "Q3_Lerp2Origin: invalid entID %d\n", entID);
		return;
	}
	
	if ( ent->client || Q_stricmp(ent->classname, "target_scriptrunner") == 0 )
	{
		G_DebugPrint( WL_ERROR, "Q3_Lerp2Origin: ent %d is NOT a mover!\n", entID);
		return;
	}

	if ( ent->s.eType != ET_MOVER )
	{
		ent->s.eType = ET_MOVER;
	}

	moverState = ent->moverState;

	if ( moverState == MOVER_POS1 || moverState == MOVER_2TO1 )
	{
		VectorCopy( ent->r.currentOrigin, ent->pos1 );
		VectorCopy( origin, ent->pos2 );

		moverState = MOVER_1TO2;
	}
	else if ( moverState == MOVER_POS2 || moverState == MOVER_1TO2 )
	{
		VectorCopy( ent->r.currentOrigin, ent->pos2 );
		VectorCopy( origin, ent->pos1 );

		moverState = MOVER_2TO1;
	}

	InitMoverTrData( ent );	//FIXME: This will probably break normal things that are being moved...

	ent->s.pos.trDuration = duration;

	// start it going
	MatchTeam( ent, moverState, level.time );
	//SetMoverState( ent, moverState, level.time );

	ent->reached = moverCallback;
	if ( ent->damage )
	{
		ent->blocked = Blocked_Mover;
	}
	if ( taskID != -1 )
	{
		trap_ICARUS_TaskIDSet( ent, TID_MOVE_NAV, taskID );
	}
	// starting sound
	G_PlayDoorLoopSound( ent );//start looping sound
	G_PlayDoorSound( ent, BMS_START );	//play start sound

	trap_LinkEntity( ent );
}

static void Q3_SetOriginOffset( int entID, int axis, float offset )
{	
	gentity_t	*ent = &g_entities[entID];
	vec3_t origin;
	float duration;

	if(!ent)
	{
		G_DebugPrint( WL_WARNING, "Q3_SetOriginOffset: invalid entID %d\n", entID);
		return;
	}
	
	if ( ent->client || Q_stricmp(ent->classname, "target_scriptrunner") == 0 )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetOriginOffset: ent %d is NOT a mover!\n", entID);
		return;
	}

	VectorCopy( ent->s.origin, origin );
	origin[axis] += offset;
	duration = 0;
	if ( ent->speed )
	{
		duration = fabs(offset)/fabs(ent->speed)*1000.0f;
	}
	Q3_Lerp2Origin( -1, entID, origin, duration );
}

/*
=============
Q3_SetEnemy

Sets the enemy of an entity
=============
*/
static void Q3_SetEnemy(int entID, const char *name)
{
	gentity_t *ent = &g_entities[entID], *enemy;
	if (!ent->client) return;
	if (!Q_stricmp(name, "none") || !Q_stricmp(name, "null"))
	{ if (ent->NPC) G_ClearEnemy(ent); else ent->enemy = NULL; return; }
	enemy = G_Find(NULL, FOFS(targetname), name);
	if (!enemy) enemy = G_Find(NULL, FOFS(script_targetname), name);
	if (BG_IsCooperativeGametype(g_gametype.integer) && (!Q_stricmp(name, "player") || (!enemy && !Q_stricmp(name, "kyle"))))
		enemy = G_CampaignPlayer();
	if (!enemy || !enemy->inuse || enemy == ent) return;
	G_SetEnemy(ent, enemy);
	if (ent->NPC) ent->cantHitEnemyCounter = 0;
}


/*
=============
Q3_SetLeader

Sets the leader of an NPC
=============
*/
static void Q3_SetLeader( int entID, const char *name )
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetLeader: invalid entID %d\n", entID);
		return;
	}

	if ( !ent->client )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetLeader: ent %d is NOT a player or NPC!\n", entID);
		return;
	}

	if( !Q_stricmp("NONE", name) || !Q_stricmp("NULL", name))
	{
		ent->client->leader = NULL;
	}
	else
	{
		gentity_t	*leader = G_Find( NULL, FOFS(targetname), (char *) name);

		if(leader == NULL)
		{
			//[CoOp]
			//no leader error
			G_DebugPrint( WL_ERROR,"Q3_SetLeader: unable to locate Leader: '%s'\n", name );
			//G_DebugPrint( WL_ERROR,"Q3_SetEnemy: unable to locate enemy: '%s'\n", name );
			//[/CoOp]
			return;
		}
		else if(leader->health <= 0)
		{
			//G_DebugPrint( WL_ERROR,"Q3_SetEnemy: ERROR - desired enemy has health %d\n", enemy->health );
			return;
		}
		else
		{
			ent->client->leader = leader;
		}
	}
}

/*
=============
Q3_SetNavGoal

Sets the navigational goal of an entity
=============
*/
static qboolean Q3_SetNavGoal( int entID, const char *name )
{
	gentity_t	*ent  = &g_entities[ entID ];
	vec3_t		goalPos;

	if ( !ent->health )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetNavGoal: tried to set a navgoal (\"%s\") on a corpse! \"%s\"\n", name, ent->script_targetname );
		return qfalse;
	}
	if ( !ent->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetNavGoal: tried to set a navgoal (\"%s\") on a non-NPC: \"%s\"\n", name, ent->script_targetname );
		return qfalse;
	}
	if ( !ent->NPC->tempGoal )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetNavGoal: tried to set a navgoal (\"%s\") on a dead NPC: \"%s\"\n", name, ent->script_targetname );
		return qfalse;
	}
	if ( !ent->NPC->tempGoal->inuse )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetNavGoal: NPC's (\"%s\") navgoal is freed: \"%s\"\n", name, ent->script_targetname );
		return qfalse;
	}
	if( Q_stricmp( "null", name) == 0
		|| Q_stricmp( "NULL", name) == 0 )
	{
		ent->NPC->goalEntity = NULL;
		trap_ICARUS_TaskIDComplete( ent, TID_MOVE_NAV );
		return qfalse;
	}
	else
	{
		//Get the position of the goal
		if ( TAG_GetOrigin2( NULL, name, goalPos ) == qfalse )
		{
			gentity_t	*targ = G_Find(NULL, FOFS(targetname), (char*)name);
			if ( !targ )
			{
				G_DebugPrint( WL_ERROR, "Q3_SetNavGoal: can't find NAVGOAL \"%s\"\n", name );
				return qfalse;
			}
			else
			{
				ent->NPC->goalEntity = targ;
				ent->NPC->goalRadius = fabsf(ent->r.maxs[0]) + fabsf(targ->r.maxs[0]);
				ent->NPC->aiFlags &= ~NPCAI_TOUCHED_GOAL;
				return qtrue;
			}
		}
		else
		{
			int	goalRadius = TAG_GetRadius( NULL, name );
			NPC_SetMoveGoal( ent, goalPos, goalRadius, qtrue, -1, NULL );
			//We know we want to clear the lastWaypoint here
			ent->NPC->goalEntity->lastWaypoint = WAYPOINT_NONE;
			ent->NPC->aiFlags &= ~NPCAI_TOUCHED_GOAL;
	#ifdef _DEBUG
			//this is *only* for debugging navigation
			ent->NPC->tempGoal->target = G_NewString( name );
	#endif// _DEBUG
		return qtrue;
		}
	}
	return qfalse;
}
/*
============
SetLowerAnim
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: int animID
============
*/
static void SetLowerAnim( int entID, int animID)
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "SetLowerAnim: invalid entID %d\n", entID);
		return;
	}

	if ( !ent->client )
	{
		G_DebugPrint( WL_ERROR, "SetLowerAnim: ent %d is NOT a player or NPC!\n", entID);
		return;
	}

	G_SetAnim(ent,NULL,SETANIM_LEGS,animID,SETANIM_FLAG_RESTART|SETANIM_FLAG_HOLD|SETANIM_FLAG_OVERRIDE,0);
}

/*
============
SetUpperAnim 
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: int animID
============
*/
static void SetUpperAnim ( int entID, int animID)
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "SetUpperAnim: invalid entID %d\n", entID);
		return;
	}

	if ( !ent->client )
	{
		G_DebugPrint( WL_ERROR, "SetLowerAnim: ent %d is NOT a player or NPC!\n", entID);
		return;
	}

	G_SetAnim(ent,NULL,SETANIM_TORSO,animID,SETANIM_FLAG_RESTART|SETANIM_FLAG_HOLD|SETANIM_FLAG_OVERRIDE,0);
}

/*
=============
Q3_SetAnimUpper

Sets the upper animation of an entity
=============
*/
static unsigned char campaignMissingAnim[MAX_ANIM_FILES][(MAX_ANIMATIONS + 7) / 8];
static void Q3_ReportMissingAnimation(int entID, int animID, const char *anim_name)
{
	int index = g_entities[entID].localAnimIndex;
	if (index >= 0 && index < MAX_ANIM_FILES && animID >= 0 && animID < MAX_ANIMATIONS) {
		unsigned char *seen = &campaignMissingAnim[index][animID >> 3];
		unsigned char bit = (unsigned char)(1u << (animID & 7));
		if (*seen & bit) return;
		*seen |= bit;
	}
	G_Printf(S_COLOR_YELLOW "Campaign animation: actor %d (%s), animset %d has no frames for '%s'; continuing script (once per animation set/sequence).\n",
		entID, g_entities[entID].script_targetname ? g_entities[entID].script_targetname :
		(g_entities[entID].targetname ? g_entities[entID].targetname : "unnamed"), index, anim_name);
}

static qboolean Q3_SetAnimUpper( int entID, const char *anim_name )
{
	if (!g_entities[entID].client) return qfalse;
	int			animID = 0;

	animID = GetIDForString( animTable, anim_name );

	if( animID == -1 )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetAnimUpper: unknown animation sequence '%s'\n", anim_name );
		return qfalse;
	}

	if (!BG_HasAnimation(g_entities[entID].localAnimIndex, animID))
	{
		Q3_ReportMissingAnimation(entID, animID, anim_name);
		return qfalse;
	}

	SetUpperAnim( entID, animID );
	// BG_SetAnim can refuse an override (or an unavailable animation). Never
	// mistake a previous -1 hold for a newly started task: it will never expire.
	return g_entities[entID].client->ps.torsoAnim == animID &&
		g_entities[entID].client->ps.torsoTimer > 0;
}

/*
=============
Q3_SetAnimLower

Sets the lower animation of an entity
=============
*/
static qboolean Q3_SetAnimLower( int entID, const char *anim_name )
{
	if (!g_entities[entID].client) return qfalse;
	int			animID = 0;

	//FIXME: Setting duck anim does not actually duck!

	animID = GetIDForString( animTable, anim_name );

	if( animID == -1 )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetAnimLower: unknown animation sequence '%s'\n", anim_name );
		return qfalse;
	}
	
	if (!BG_HasAnimation(g_entities[entID].localAnimIndex, animID))
	{
		Q3_ReportMissingAnimation(entID, animID, anim_name);
		return qfalse;
	}

	SetLowerAnim( entID, animID );
	return g_entities[entID].client->ps.legsAnim == animID &&
		g_entities[entID].client->ps.legsTimer > 0;
}

/*
============
Q3_SetAnimHoldTime
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: int int_data
  Argument		: qboolean lower
============
*/
static void Q3_SetAnimHoldTime(int entID, int duration, qboolean lower)
{
	gentity_t *ent = &g_entities[entID];
	if (!ent->client) return;
	if (duration < -1) duration = 0;
	// A permanent pose is a state change, not a timer that can finish.
	// Complete an older finite animation wait before installing the hold.
	if (duration == -1) {
		if (lower) BG_SetLegsAnimTimer(&ent->client->ps, 0);
		else BG_SetTorsoAnimTimer(&ent->client->ps, 0);
	}
	if (lower) BG_SetLegsAnimTimer(&ent->client->ps, duration);
	else BG_SetTorsoAnimTimer(&ent->client->ps, duration);
}

//[CoOp]
//[SuperDindon]
//==========
static void Q3_SetPlayerTeam( int entID, char *data )
{
	gentity_t	*ent  = &g_entities[entID];

	if (!ent)
		return;

	if (!ent->client)
		return;

	{
		int team = GetIDForString(TeamTable, data);
		if (team < 0) {
			if (!Q_stricmp(data, "player") || !Q_stricmp(data, "TEAM_PLAYER")) team = NPCTEAM_PLAYER;
			else if (!Q_stricmp(data, "enemy") || !Q_stricmp(data, "TEAM_ENEMY")) team = NPCTEAM_ENEMY;
			else if (!Q_stricmp(data, "neutral") || !Q_stricmp(data, "TEAM_NEUTRAL")) team = NPCTEAM_NEUTRAL;
			else if (!Q_stricmp(data, "free") || !Q_stricmp(data, "TEAM_FREE")) team = NPCTEAM_FREE;
		}
		if (team < NPCTEAM_FREE || team >= NPCTEAM_NUM_TEAMS) return;
		ent->client->playerTeam = team;
		// An authored allegiance change must not leave the MP NPC team stale.
		if (ent->NPC && BG_IsCooperativeGametype(g_gametype.integer))
		{
			ent->s.teamowner = team;
			ent->client->sess.sessionTeam = team;
			ent->client->ps.persistant[PERS_TEAM] = team;
		}
	}
}

//==========
static void Q3_SetEnemyTeam( int entID, char *data )
{
	gentity_t	*ent  = &g_entities[entID];

	if (!ent)
		return;

	if (!ent->client)
		return;

	ent->client->enemyTeam = GetIDForString(TeamTable,data);
}
//[/CoOp]
//[/SuperDindon]

//[CoOp]
// Preserve the player's profile/menu loadout in GT_COOPERATIVE/GT_SINGLEPLAYER.
// Some JK2/JA SP spawn scripts target "player" and try to force Kyle/Jaden
// weapons or Force levels.  That is correct for vanilla SP, but in this MP/OBP
// profile-menu flow it overwrites the configuration the user just selected.
// Keep scripts free to modify NPCs/cinematics, but ignore loadout-only script
// changes on the real player.
static qboolean Q3_PreserveProfileLoadoutForSPPlayer(gentity_t *ent)
{
	return ent && ent->client && !ent->NPC && ent->s.number >= 0 && ent->s.number < level.maxclients &&
		!(ent->r.svFlags & SVF_BOT) &&
		(BG_IsCooperativeGametype(g_gametype.integer) || G_UsingSPMapProgression());
}
//[/CoOp]


/*
============
Q3_SetHealth
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: int data
============
*/
static void Q3_SetHealth( int entID, int data )
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetHealth: invalid entID %d\n", entID);
		return;
	}
	
	if ( data < 0 )
	{
		data = 0;
	}

	ent->health = data;

	if(!ent->client)
	{
		return;
	}

	// Vanilla SP permits scripts to raise an NPC above its original maximum.
	// Korriban uses one-health cinematic NPCs and assigns combat health later.
	if (ent->NPC && BG_IsCooperativeGametype(g_gametype.integer))
	{
		if (data > ent->maxHealth) ent->maxHealth = data;
		if (data > ent->client->ps.stats[STAT_MAX_HEALTH])
			ent->client->ps.stats[STAT_MAX_HEALTH] = data;
		if (data > ent->client->pers.maxHealth) ent->client->pers.maxHealth = data;
	}
	ent->client->ps.stats[STAT_HEALTH] = data;

	if ( ent->client->ps.stats[STAT_HEALTH] > ent->client->ps.stats[STAT_MAX_HEALTH] )
	{
		ent->health = ent->client->ps.stats[STAT_HEALTH] = ent->client->ps.stats[STAT_MAX_HEALTH];
	}
	if ( data == 0 )
	{
		ent->health = 1;
		if ( ent->client->sess.sessionTeam == TEAM_SPECTATOR )
		{ //this would be silly
			return;
		}

		ent->flags &= ~FL_GODMODE;
		ent->client->ps.stats[STAT_HEALTH] = ent->health = -999;
		player_die (ent, ent, ent, 100000, MOD_FALLING);
	}
}


/*
============
Q3_SetArmor
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: int data
============
*/
static void Q3_SetArmor( int entID, int data )
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetArmor: invalid entID %d\n", entID);
		return;
	}
	
	if(!ent->client)
	{
		return;
	}

	ent->client->ps.stats[STAT_ARMOR] = data;
	if ( ent->client->ps.stats[STAT_ARMOR] > ent->client->ps.stats[STAT_MAX_ARMOR] )
	{
		ent->client->ps.stats[STAT_ARMOR] = ent->client->ps.stats[STAT_MAX_ARMOR];
	}
}


/*
============
Q3_SetBState
  Description	: 
  Return type	: static qboolean 
  Argument		:  int entID
  Argument		: const char *bs_name
FIXME: this should be a general NPC wrapper function 
	that is called ANY time	a bState is changed...
============
*/
//[CoOp]
void ClearNPCGlobals( void );
//[/CoOp]
static qboolean Q3_SetBState( int entID, const char *bs_name )
{
	gentity_t	*ent  = &g_entities[entID];
	int		bSID;
	// ICARUS may call this synchronously from another NPC's behavior. Local
	// saves preserve nested callbacks and that caller's already-built command.
	gentity_t *previousNPC = NPC;
	gNPC_t *previousNPCInfo = NPCInfo;
	gclient_t *previousClient = client;
	usercmd_t previousCommand = ucmd;

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetBState: invalid entID %d\n", entID);
		return qtrue;
	}
	
	if ( !ent->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetBState: '%s' is not an NPC\n", ent->targetname );
		return qtrue;//ok to complete
	}

	//[CoOp]
	//some of the below called functions use the NPCGlobals, make sure they've been set up.
	SetNPCGlobals(ent);
	//[/CoOp]
	bSID = GetIDForString( BSTable, bs_name );
	if ( bSID > -1 )
	{
		if ( bSID == BS_SEARCH || bSID == BS_WANDER )
		{
			//FIXME: Reimplement
			
			if( ent->waypoint != WAYPOINT_NONE )
			{
				NPC_BSSearchStart( ent->waypoint, (bState_t)bSID );
			}
			else
			{
				ent->waypoint = NAV_FindClosestWaypointForEnt( ent, WAYPOINT_NONE );

				if( ent->waypoint != WAYPOINT_NONE )
				{
					NPC_BSSearchStart( ent->waypoint, (bState_t)bSID );
				}
				/*else if( ent->lastWaypoint >=0 && ent->lastWaypoint < num_waypoints )
				{
					NPC_BSSearchStart( ent->lastWaypoint, bSID );
				}
				else if( ent->lastValidWaypoint >=0 && ent->lastValidWaypoint < num_waypoints )
				{
					NPC_BSSearchStart( ent->lastValidWaypoint, bSID );
				}*/
				else
				{
					G_DebugPrint( WL_ERROR, "Q3_SetBState: '%s' is not in a valid waypoint to search from!\n", ent->targetname );
					NPC = previousNPC; NPCInfo = previousNPCInfo; client = previousClient;
					ucmd = previousCommand;
					return qtrue;
				}
			}
		}
		

		ent->NPC->tempBehavior = BS_DEFAULT;//need to clear any temp behaviour
		if ( ent->NPC->behaviorState == BS_NOCLIP && bSID != BS_NOCLIP )
		{//need to rise up out of the floor after noclipping
			ent->r.currentOrigin[2] += 0.125;
			G_SetOrigin( ent, ent->r.currentOrigin );
		}
		ent->NPC->behaviorState = (bState_t)bSID;
		if ( bSID == BS_DEFAULT )
		{
			ent->NPC->defaultBehavior = (bState_t)bSID;
		}
	}

	// Restore the interrupted actor before returning to its behavior/script.
	NPC = previousNPC; NPCInfo = previousNPCInfo; client = previousClient;
	ucmd = previousCommand;

	ent->NPC->aiFlags &= ~NPCAI_TOUCHED_GOAL;

//	if ( bSID == BS_FLY )
//	{//FIXME: need a set bState wrapper
//		ent->client->moveType = MT_FLYSWIM;
//	}
//	else
	{
		//FIXME: these are presumptions!
		//Q3_SetGravity( entID, g_gravity->value );
		//ent->client->moveType = MT_RUNJUMP;
	}

	if ( bSID == BS_NOCLIP )
	{
		ent->client->noclip = qtrue;
	}
	else
	{
		ent->client->noclip = qfalse;
	}

/*
	if ( bSID == BS_FACE || bSID == BS_POINT_AND_SHOOT || bSID == BS_FACE_ENEMY )
	{
		ent->NPC->aimTime = level.time + 5 * 1000;//try for 5 seconds
		return qfalse;//need to wait for task complete message
	}
*/

//	if ( bSID == BS_SNIPER || bSID == BS_ADVANCE_FIGHT )
	if ( bSID == BS_ADVANCE_FIGHT )
	{
		return qfalse;//need to wait for task complete message
	}

/*
	if ( bSID == BS_SHOOT || bSID == BS_POINT_AND_SHOOT )
	{//Let them shoot right NOW
		ent->NPC->shotTime = ent->attackDebounceTime = level.time;
	}
*/
	if ( bSID == BS_JUMP )
	{
		ent->NPC->jumpState = JS_FACING;
	}

	return qtrue;//ok to complete
}


/*
============
Q3_SetTempBState
  Description	: 
  Return type	: static qboolean 
  Argument		:  int entID
  Argument		: const char *bs_name
============
*/
static qboolean Q3_SetTempBState( int entID, const char *bs_name )
{
	gentity_t	*ent  = &g_entities[entID];
	int		bSID;

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetTempBState: invalid entID %d\n", entID);
		return qtrue;
	}
	
	if ( !ent->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetTempBState: '%s' is not an NPC\n", ent->targetname );
		return qtrue;//ok to complete
	}

	bSID = GetIDForString( BSTable, bs_name );
	if ( bSID > -1 )
	{
		ent->NPC->tempBehavior = (bState_t)bSID;
	}

/*
	if ( bSID == BS_FACE || bSID == BS_POINT_AND_SHOOT || bSID == BS_FACE_ENEMY )
	{
		ent->NPC->aimTime = level.time + 5 * 1000;//try for 5 seconds
		return qfalse;//need to wait for task complete message
	}
*/

/*
	if ( bSID == BS_SHOOT || bSID == BS_POINT_AND_SHOOT )
	{//Let them shoot right NOW
		ent->NPC->shotTime = ent->attackDebounceTime = level.time;
	}
*/
	return qtrue;//ok to complete
}


/*
============
Q3_SetDefaultBState
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: const char *bs_name
============
*/
static void Q3_SetDefaultBState( int entID, const char *bs_name )
{
	gentity_t	*ent  = &g_entities[entID];
	int		bSID;

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetDefaultBState: invalid entID %d\n", entID);
		return;
	}
	
	if ( !ent->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetDefaultBState: '%s' is not an NPC\n", ent->targetname );
		return;
	}

	bSID = GetIDForString( BSTable, bs_name );
	if ( bSID > -1 )
	{
		ent->NPC->defaultBehavior = (bState_t)bSID;
	}
}

//[CoOp]
//[SuperDindon]
#define SET_NPC(s) gentity_t	*ent = &g_entities[entID];\
	if (!ent->NPC) return;\
	ent->NPC->s = data;

#define SET_NPCSTAT(s) gentity_t	*ent = &g_entities[entID];\
	if (!ent->NPC) return;\
	ent->NPC->stats.s = data;
	//ent->NPC->rstats.s = data;
//[CoOp]
//[SuperDindon]

/*
============
Q3_SetDPitch
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: float data
============
*/
//[SPPortComplete]
//[CoOp]
static qboolean Q3_SetDPitch( int entID, float data )
{
	//[CoOp]
	int pitchMin;
	int pitchMax;
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent->inuse )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetDPitch: invalid entID %d\n", entID);
		return qfalse;
	}
	
	if (ent->client && !ent->NPC && BG_IsCooperativeGametype(g_gametype.integer))
	{
		vec3_t angles;
		VectorCopy(ent->client->ps.viewangles, angles);
		angles[PITCH] = AngleNormalize180(data);
		Q3_SetAngles(entID, angles);
		return qfalse; // already applied, no NPC turn callback
	}
	if ( !ent->NPC || !ent->client )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetDPitch: '%s' is not an NPC\n", ent->targetname );
		return qfalse;
	}
	
	pitchMin = -ent->client->renderInfo.headPitchRangeUp + 1;
	pitchMax = ent->client->renderInfo.headPitchRangeDown - 1;

	//clamp angle to -180 -> 180
	data = AngleNormalize180( data );

	//Clamp it to my valid range
	if ( data < -1 )
	{
		if ( data < pitchMin )
		{
			data = pitchMin;
		}
	}
	else if ( data > 1 )
	{
		if ( data > pitchMax )
		{
			data = pitchMax;
		}
	}

	ent->NPC->lockedDesiredPitch = ent->NPC->desiredPitch = data;
	return qtrue;
	//G_DebugPrint( WL_WARNING, "Q3_SetDPitch: NOT SUPPORTED IN MP\n");
	//[/CoOp]
}


/*
============
Q3_SetDYaw
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: float data
============
*/
static qboolean Q3_SetDYaw( int entID, float data )
{
	//[CoOp]
	gentity_t	*ent  = &g_entities[entID];
	
	if ( !ent->inuse )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetDYaw: invalid entID %d\n", entID);
		return qfalse;
	}
	
	if (ent->client && !ent->NPC && BG_IsCooperativeGametype(g_gametype.integer))
	{
		vec3_t angles;
		VectorCopy(ent->client->ps.viewangles, angles);
		angles[YAW] = AngleNormalize360(data);
		Q3_SetAngles(entID, angles);
		return qfalse; // already applied, no NPC turn callback
	}
	if ( !ent->NPC || !ent->client )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetDYaw: '%s' is not an NPC\n", ent->targetname );
		return qfalse;
	}

	if(!ent->enemy)
	{//don't mess with this if they're aiming at someone
		ent->NPC->lockedDesiredYaw = ent->NPC->desiredYaw = ent->s.angles[1] = data;
		return qtrue;
	}
	else
	{
		G_DebugPrint( WL_WARNING, "Could not set DYAW: '%s' has an enemy (%s)!\n", ent->targetname, ent->enemy->targetname );
	}
	return qfalse;
	//[/CoOp]
}
//[/SPPortComplete]



/*
============
Q3_SetShootDist
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: float data
============
*/
static void Q3_SetShootDist( int entID, float data )
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetShootDist: NOT SUPPORTED IN MP\n");
	SET_NPCSTAT(shootDistance);
//[/CoOp]
//[/SuperDindon]
	return;
}


/*
============
Q3_SetVisrange
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: float data
============
*/
static void Q3_SetVisrange( int entID, float data )
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetVisrange: NOT SUPPORTED IN MP\n");
	SET_NPCSTAT(visrange);
//[/CoOp]
//[/SuperDindon]
	return;
}


/*
============
Q3_SetEarshot
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: float data
============
*/
static void Q3_SetEarshot( int entID, float data )
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetEarshot: NOT SUPPORTED IN MP\n");
	SET_NPCSTAT(earshot);
//[/CoOp]
//[/SuperDindon]
	return;
}


/*
============
Q3_SetVigilance
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: float data
============
*/
static void Q3_SetVigilance( int entID, float data )
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetVigilance: NOT SUPPORTED IN MP\n");
	SET_NPCSTAT(vigilance);
//[/CoOp]
//[/SuperDindon]
	return;
}


/*
============
Q3_SetVFOV
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: int data
============
*/
static void Q3_SetVFOV( int entID, int data )
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetVFOV: NOT SUPPORTED IN MP\n");
	SET_NPCSTAT(vfov);
//[/CoOp]
//[/SuperDindon]
	return;
}


/*
============
Q3_SetHFOV
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: int data
============
*/
static void Q3_SetHFOV( int entID, int data )
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetHFOV: NOT SUPPORTED IN MP\n");
	SET_NPCSTAT(hfov);
//[/CoOp]
//[/SuperDindon]
	return;
}


/*
============
Q3_SetWidth
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: float data
============
*/
static void Q3_SetWidth( int entID, int data )
{
	//[CoOp]
	gentity_t	*ent  = &g_entities[entID];
	
	if ( !ent )
	{
		G_DebugPrint(WL_WARNING, "Q3_SetWidth: invalid entID %d\n", entID);
		return;
	}
	
	if ( !ent->NPC )
	{
		G_DebugPrint(WL_ERROR, "Q3_SetWidth: '%s' is not an NPC\n", ent->targetname );
		return;
	}

	ent->r.maxs[0] = ent->r.maxs[1] =  data;
	ent->r.mins[0] = ent->r.mins[1] = -data;
	//G_DebugPrint( WL_WARNING, "Q3_SetWidth: NOT SUPPORTED IN MP\n");
	//return;
	//[/CoOp]
}

/*
============
Q3_SetTimeScale
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: const char *data
============
*/
static void Q3_SetTimeScale( int entID, const char *data )
{
	// Native SP ignores authored slow motion during fast-forward. Otherwise a
	// scene can undo the skip without clearing its fast-forward latch.
	if (skippingCutscene && BG_IsCooperativeGametype(g_gametype.integer)) return;
	trap_Cvar_Set("timescale", data);
}


/*
============
Q3_SetInvisible
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: qboolean invisible
============
*/
//[CoOp] changed to nonstatic so we can use it in g_camera.c
void Q3_SetInvisible( int entID, qboolean invisible )
//static void Q3_SetInvisible( int entID, qboolean invisible )
//[/CoOp]
{
	gentity_t	*self  = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetInvisible: invalid entID %d\n", entID);
		return;
	}
	
	if ( invisible )
	{
		self->s.eFlags |= EF_NODRAW;
		if ( self->client )
		{
			self->client->ps.eFlags |= EF_NODRAW;
		}
		if (G_CampaignPrivateCheckpointPlayer(self)) G_CampaignSetPrivateCheckpointContents(self, 0);
		else self->r.contents = 0;
	}
	else
	{
		self->s.eFlags &= ~EF_NODRAW;
		if ( self->client )
		{
			self->client->ps.eFlags &= ~EF_NODRAW;
		}
	}
}

/*
============
Q3_SetVampire
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: qboolean vampire
============
*/
static void Q3_SetVampire(int entID, qboolean vampire)
{
	gentity_t *ent = &g_entities[entID];
	// The MP renderer already supports persistent translucent actor color.
	if (ent->client) ent->client->ps.customRGBA[3] = vampire ? 80 : 255;
	ent->s.customRGBA[3] = vampire ? 80 : 255;
}
/*
============
Q3_SetGreetAllies
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: qboolean greet
============
*/
static void Q3_SetGreetAllies(int entID, qboolean add)
{
	gNPC_t *npc = g_entities[entID].NPC;
	if (!npc) return;
	if (add) npc->aiFlags |= NPCAI_GREET_ALLIES;
	else npc->aiFlags &= ~NPCAI_GREET_ALLIES;
}


/*
============
Q3_SetViewTarget 
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: const char *name
============
*/
static qboolean Q3_SetViewTarget (int entID, const char *name)
{
	//[CoOp]
	gentity_t	*self  = &g_entities[entID];
	gentity_t	*viewtarget = G_Find( NULL, FOFS(targetname), (char *) name);
	vec3_t		viewspot, selfspot, viewvec, viewangles;
	qboolean pending;

	if ( !self->inuse )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetViewTarget: invalid entID %d\n", entID);
		return qfalse;
	}
	
	if ( !self->client )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetViewTarget: '%s' is not a player/NPC!\n", self->targetname );
		return qfalse;
	}
	
	//FIXME: Exception handle here
	if (viewtarget == NULL)
	{
		//[CoOp]
		//chances are that the players just haven't spawned yet, just use the spawnpoint
		//as the view target
		if(!strcmp(name, "player"))
		{
			viewtarget = G_CampaignPlayer();
			if (!viewtarget) {
				vec3_t spawnAngles;
				viewtarget = SelectSPSpawnPoint(viewspot, spawnAngles);
			}
		}

		if(!viewtarget)
		{
			G_DebugPrint( WL_WARNING, "Q3_SetViewTarget: can't find ViewTarget: '%s'\n", name );
			return qfalse;
		}
		//[/CoOp]
	}
	
	VectorCopy ( self->client->ps.origin, selfspot );
	selfspot[2] += self->client->ps.viewheight;

	if ( viewtarget->client && !skippingCutscene ) 
	{
		VectorCopy ( viewtarget->client->renderInfo.eyePoint, viewspot );
	}
	else
	{
		VectorCopy ( viewtarget->r.currentOrigin, viewspot );
	}
	
	VectorSubtract( viewspot, selfspot, viewvec );
	
	vectoangles( viewvec, viewangles );

	if (!self->NPC && BG_IsCooperativeGametype(g_gametype.integer)) {
		Q3_SetAngles(entID, viewangles);
		return qfalse;
	}
	pending = Q3_SetDYaw( entID, viewangles[YAW] );
	if ( !skippingCutscene )
	{
		if (Q3_SetDPitch( entID, viewangles[PITCH] )) pending = qtrue;
	}
	return pending;
}


/*
============
Q3_SetWatchTarget 
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: const char *name
============
*/
static void Q3_SetWatchTarget (int entID, const char *name)
{
	//[CoOp]
	gentity_t	*self  = &g_entities[entID];
	gentity_t	*watchTarget = NULL;

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetWatchTarget: invalid entID %d\n", entID);
		return;
	}
	
	if ( !self->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetWatchTarget: '%s' is not an NPC!\n", self->targetname );
		return;
	}
	
	if ( Q_stricmp( "NULL", name ) == 0 || Q_stricmp( "NONE", name ) == 0 || ( self->targetname && (Q_stricmp( self->targetname, name ) == 0) ) )
	{//clearing watchTarget
		self->NPC->watchTarget = NULL;
		return;
	}

	watchTarget = G_Find( NULL, FOFS(targetname), (char *) name);
	if ( watchTarget == NULL )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetWatchTarget: can't find WatchTarget: '%s'\n", name );
		return;
	}
	
	self->NPC->watchTarget = watchTarget;

	/*
	G_DebugPrint( WL_WARNING, "Q3_SetWatchTarget: NOT SUPPORTED IN MP\n");
	return;
	*/
	//[/CoOp]
}

void Q3_SetLoopSound(int entID, const char *name)
{
	sfxHandle_t	index;
	gentity_t	*self  = &g_entities[entID];

	if ( Q_stricmp( "NULL", name ) == 0 || Q_stricmp( "NONE", name )==0)
	{
		self->s.loopSound = 0;
		self->s.loopIsSoundset = qfalse;
		return;
	}

	index = G_SoundIndex( (char*)name );

	if (index)
	{
		self->s.loopSound = index;
		self->s.loopIsSoundset = qfalse;
	}
	else
	{
		G_DebugPrint( WL_WARNING, "Q3_SetLoopSound: can't find sound file: '%s'\n", name );
	}
}

void Q3_SetICARUSFreeze( int entID, const char *name, qboolean freeze )
{
	gentity_t	*self  = G_Find( NULL, FOFS(targetname), name );
	if ( !self )
	{//hmm, targetname failed, try script_targetname?
		self = G_Find( NULL, FOFS(script_targetname), name );
	}

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetICARUSFreeze: invalid ent %s\n", name);
		return;
	}
	
	if ( freeze )
	{
		self->r.svFlags |= SVF_ICARUS_FREEZE;
	}
	else
	{
		self->r.svFlags &= ~SVF_ICARUS_FREEZE;
	}
}

/*
============
Q3_SetViewEntity
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: const char *name
============
*/
// Scripted remote view/control never transfers ownership of a human client.
// A private portal supplies the remote actor/panel PVS while the body stays put.
static usercmd_t remoteCommands[MAX_CLIENTS];
static gentity_t *RemoteTarget(gentity_t *owner)
{
	gentity_t *target;
	int number;
	if (!owner || !owner->inuse || !owner->client || owner->s.number < 0 || owner->s.number >= level.maxclients ||
		(owner->r.svFlags & SVF_BOT) || owner->client->pers.connected != CON_CONNECTED ||
		owner->client->sess.sessionTeam == TEAM_SPECTATOR || owner->health <= 0 ||
		!BG_IsCooperativeGametype(g_gametype.integer)) return NULL;
	number = owner->client->scriptViewEntity;
	if (number < MAX_CLIENTS || number >= ENTITYNUM_WORLD) return NULL;
	target = &g_entities[number];
	if (!target->inuse || target->s.userInt2 != owner->client->scriptViewGeneration) return NULL;
	if (G_IsPanelTurret(target))
	{
		if (target->activator != owner || target->genericValue1 != owner->s.userInt2 ||
			((target->spawnflags & 1) && target->health <= 0)) return NULL;
	}
	else if (!target->client || !target->NPC || target->s.eType != ET_NPC || target->health <= 0) return NULL;
	return target;
}
void Q3_RemoteViewRelease(gentity_t *owner)
{
	int portalNum;
	gentity_t *panel = NULL;
	qboolean wasViewing;
	if (!owner || !owner->client || owner->s.number < 0 || owner->s.number >= level.maxclients) return;
	wasViewing = owner->client->scriptViewEntity >= MAX_CLIENTS && owner->client->scriptViewEntity < ENTITYNUM_WORLD;
	if (wasViewing)
	{
		gentity_t *target = &g_entities[owner->client->scriptViewEntity];
		if (G_IsPanelTurret(target) && target->s.userInt2 == owner->client->scriptViewGeneration &&
			target->activator == owner && target->genericValue1 == owner->s.userInt2) panel = target;
	}
	portalNum = owner->client->scriptViewPortal;
	owner->client->scriptViewEntity = owner->client->scriptViewPortal = ENTITYNUM_NONE;
	owner->client->scriptViewGeneration = owner->client->scriptViewButtons = 0;
	memset(&remoteCommands[owner->s.number], 0, sizeof(remoteCommands[owner->s.number]));
	if (portalNum >= MAX_CLIENTS && portalNum < ENTITYNUM_WORLD)
	{
		gentity_t *portal = &g_entities[portalNum];
		if (portal->inuse && portal->classname && !strcmp(portal->classname, "script_view_portal") &&
			portal->r.ownerNum == owner->s.number && portal->count == owner->s.userInt2) G_FreeEntity(portal);
	}
	if (wasViewing)
	{
		SetClientViewAngle(owner, scriptActors[owner->s.number].viewAngles);
		if (owner->client->pers.connected == CON_CONNECTED) trap_SendServerCommand(owner->s.number, "spView -1");
	}
	if (panel) G_PanelTurretRelease(panel, owner, owner->s.userInt2);
}
static void ScriptViewPortalThink(gentity_t *portal)
{
	gentity_t *owner, *target;
	vec3_t eye;
	int number = portal->r.ownerNum;
	if (number < 0 || number >= level.maxclients || !g_entities[number].inuse ||
		g_entities[number].s.userInt2 != portal->count || !g_entities[number].client ||
		g_entities[number].client->scriptViewPortal != portal->s.number)
	{
		/* ClientDisconnect/ClientSpawn can retire the owner before the next
		 * portal tick. The saved portal identity releases only its own panel;
		 * it must not clear a replacement client's new remote view. */
		const int targetNum = portal->s.otherEntityNum, generation = portal->genericValue1;
		const int ownerGeneration = portal->count;
		G_FreeEntity(portal);
		if (number >= 0 && number < MAX_CLIENTS && targetNum >= MAX_CLIENTS && targetNum < ENTITYNUM_WORLD)
		{
			target = &g_entities[targetNum];
			if (target->inuse && target->s.userInt2 == generation)
				G_PanelTurretRelease(target, &g_entities[number], ownerGeneration);
		}
		return;
	}
	owner = &g_entities[number];
	target = RemoteTarget(owner);
	if (!target || in_camera) { Q3_RemoteViewRelease(owner); return; }
	VectorCopy(owner->client->ps.origin, eye); eye[2] += owner->client->ps.viewheight;
	G_SetOrigin(portal, eye);
	if (G_IsPanelTurret(target)) VectorCopy(target->r.currentOrigin, portal->s.origin2);
	else { VectorCopy(target->client->ps.origin, portal->s.origin2); portal->s.origin2[2] += target->client->ps.viewheight; }
	trap_LinkEntity(portal);
	portal->nextthink = level.time + FRAMETIME;
}
void Q3_RemoteViewSync(int clientNum)
{
	gentity_t *target;
	if (clientNum < 0 || clientNum >= level.maxclients) return;
	target = RemoteTarget(&g_entities[clientNum]);
	if (target && G_IsPanelTurret(target)) trap_SendServerCommand(clientNum, va("spView %d 0 %d 1", target->s.number, target->s.userInt2));
	else if (target) trap_SendServerCommand(clientNum, va("spView %d %d %d", target->s.number, target->client->ps.viewheight, target->s.userInt2));
	else trap_SendServerCommand(clientNum, "spView -1");
}
qboolean Q3_RemoteControlled(const gentity_t *npc)
{
	int i;
	if (!npc || !npc->NPC || !BG_IsCooperativeGametype(g_gametype.integer)) return qfalse;
	for (i = 0; i < level.maxclients; ++i) if (RemoteTarget(&g_entities[i]) == npc) return qtrue;
	return qfalse;
}
qboolean Q3_RemoteViewInput(gentity_t *owner, usercmd_t *command)
{
	gentity_t *target;
	int buttons;
	if (!owner || !owner->client || owner->s.number < 0 || owner->s.number >= level.maxclients ||
		owner->client->scriptViewEntity < MAX_CLIENTS || owner->client->scriptViewEntity >= ENTITYNUM_WORLD) return qfalse;
	target = RemoteTarget(owner);
	buttons = command->buttons;
	if (!target || in_camera || (!G_IsPanelTurret(target) && (buttons & BUTTON_USE) && !(owner->client->scriptViewButtons & BUTTON_USE)))
	{ Q3_RemoteViewRelease(owner); return qfalse; }
	remoteCommands[owner->s.number] = *command;
	owner->client->scriptViewButtons = buttons;
	if (G_IsPanelTurret(target)) G_PanelTurretInput(target, owner, &remoteCommands[owner->s.number]);
	command->forwardmove = command->rightmove = command->upmove = 0;
	command->buttons = command->generic_cmd = 0;
	command->weapon = owner->client->ps.weapon;
	return qtrue;
}
qboolean Q3_RemoteNPCThink(gentity_t *npc)
{
	int i, axis;
	if (!npc || !npc->NPC || !BG_IsCooperativeGametype(g_gametype.integer)) return qfalse;
	for (i = 0; i < level.maxclients; ++i)
	{
		gentity_t *owner = &g_entities[i];
		usercmd_t command;
		if (RemoteTarget(owner) != npc) continue;
		command = remoteCommands[i];
		command.serverTime = level.time;
		command.weapon = npc->client->ps.weapon;
		command.generic_cmd = 0;
		command.buttons &= ~(BUTTON_USE | BUTTON_FORCEPOWER | BUTTON_FORCEGRIP | BUTTON_FORCE_LIGHTNING | BUTTON_FORCE_DRAIN);
		for (axis = 0; axis < 3; ++axis)
			command.angles[axis] = remoteCommands[i].angles[axis] + owner->client->ps.delta_angles[axis] - npc->client->ps.delta_angles[axis];
		VectorClear(npc->client->ps.moveDir);
		{
			gclient_t *moveClient = npc->client;
			gNPC_t *moveInfo = npc->NPC;
			const int moveGeneration = npc->s.userInt2;
			ClientThink(npc->s.number, &command);
			/* Contact damage may fire a target that retires this controlled NPC. */
			if (!npc->inuse || npc->client != moveClient || npc->NPC != moveInfo ||
				npc->s.userInt2 != moveGeneration)
			{
				if (NPC == npc) ClearNPCGlobals();
				return qtrue;
			}
		}
		npc->NPC->last_ucmd = command;
		return qtrue;
	}
	return qfalse;
}
static qboolean RemoteViewStart(gentity_t *owner, gentity_t *target)
{
	gentity_t *portal;
	gclient_t *client = owner->client;
	const int generation = target->s.userInt2, ownerGeneration = owner->s.userInt2;
	const qboolean panel = G_IsPanelTurret(target);
	int i;
	for (i = 0; i < level.maxclients; ++i) if (&g_entities[i] != owner && RemoteTarget(&g_entities[i]) == target) return qfalse;
	Q3_RemoteViewRelease(owner);
	/* Panel exit targets may retire either participant or start another view. */
	if (!target->inuse || target->s.userInt2 != generation || !owner->inuse || owner->client != client ||
		owner->s.userInt2 != ownerGeneration || owner->health <= 0 ||
		owner->client->scriptViewEntity != ENTITYNUM_NONE || in_camera) return qfalse;
	portal = G_Spawn();
	if (!portal) return qfalse;
	portal->classname = "script_view_portal";
	portal->s.eType = ET_GENERAL;
	portal->s.eFlags |= EF_NODRAW;
	portal->r.svFlags = SVF_PORTAL | SVF_SINGLECLIENT;
	portal->r.singleClient = portal->r.ownerNum = owner->s.number;
	portal->count = owner->s.userInt2;
	portal->s.otherEntityNum = target->s.number;
	portal->genericValue1 = target->s.userInt2;
	portal->r.contents = 0;
	VectorSet(portal->r.mins, -4, -4, -4); VectorSet(portal->r.maxs, 4, 4, 4);
	portal->think = ScriptViewPortalThink;
	VectorCopy(owner->client->ps.viewangles, scriptActors[owner->s.number].viewAngles);
	owner->client->scriptViewEntity = target->s.number;
	owner->client->scriptViewGeneration = target->s.userInt2;
	owner->client->scriptViewPortal = portal->s.number;
	owner->client->scriptViewButtons = owner->client->pers.cmd.buttons;
	if (panel)
	{
		target->activator = owner;
		target->genericValue1 = ownerGeneration;
		SetClientViewAngle(owner, target->s.angles);
	}
	else SetClientViewAngle(owner, target->client->ps.viewangles);
	memset(&remoteCommands[owner->s.number], 0, sizeof(remoteCommands[owner->s.number]));
	for (i = 0; i < 3; ++i) remoteCommands[owner->s.number].angles[i] =
		ANGLE2SHORT(panel ? target->s.angles[i] : target->client->ps.viewangles[i]) - owner->client->ps.delta_angles[i];
	ScriptViewPortalThink(portal);
	Q3_RemoteViewSync(owner->s.number);
	return qtrue;
}
qboolean Q3_PanelTurretView(gentity_t *owner, gentity_t *panel)
{
	if (!BG_IsCooperativeGametype(g_gametype.integer) || in_camera || !owner || !owner->inuse || !owner->client ||
		owner->s.number < 0 || owner->s.number >= level.maxclients || (owner->r.svFlags & SVF_BOT) ||
		owner->client->pers.connected != CON_CONNECTED || owner->client->sess.sessionTeam == TEAM_SPECTATOR ||
		owner->health <= 0 || owner->client->ps.emplacedIndex || owner->client->ps.m_iVehicleNum ||
		!G_IsPanelTurret(panel) || panel->activator || ((panel->spawnflags & 1) && panel->health <= 0)) return qfalse;
	return RemoteViewStart(owner, panel);
}
void Q3_SetViewEntity(int entID, const char *name)
{
	gentity_t *owner, *target;
	if (entID < 0 || entID >= MAX_GENTITIES || !name || !BG_IsCooperativeGametype(g_gametype.integer)) return;
	owner = &g_entities[entID];
	if (owner->s.number >= level.maxclients || !owner->client || owner->NPC) owner = G_CampaignPlayer();
	if (!owner || !owner->client || owner->health <= 0 || owner->client->pers.connected != CON_CONNECTED ||
		owner->client->sess.sessionTeam == TEAM_SPECTATOR || (owner->r.svFlags & SVF_BOT)) return;
	if (!Q_stricmp(name, "null") || !Q_stricmp(name, "none") || !Q_stricmp(name, "player"))
	{ Q3_RemoteViewRelease(owner); return; }
	target = G_Find(NULL, FOFS(targetname), name);
	if (!target) target = G_Find(NULL, FOFS(script_targetname), name);
	if (!target) { G_DebugPrint(WL_WARNING, "SET_VIEWENTITY could not find '%s'\n", name); return; }
	if (target->classname && !Q_stricmp(target->classname, "misc_camera") && target->use)
	{ Q3_RemoteViewRelease(owner); target->use(target, owner, owner); return; }
	if (!target->inuse || target->s.number < MAX_CLIENTS || !target->NPC || !target->client ||
		target->health <= 0 || target->s.eType != ET_NPC || in_camera || target->m_pVehicle)
	{ G_DebugPrint(WL_WARNING, "SET_VIEWENTITY requires a live non-vehicle NPC\n"); return; }
	RemoteViewStart(owner, target);
}
// Called after physical input is read. Script actions remain separate from profile setup.
void Q3_ScriptInput(gentity_t *ent, usercmd_t *command)
{
	float yaw;
	unsigned int forced;
	if (!ent || !ent->client || ent->s.number < 0 || ent->s.number >= MAX_GENTITIES ||
		!BG_IsCooperativeGametype(g_gametype.integer)) return;
	if (ent->client->forced_forwardmove) command->forwardmove = ent->client->forced_forwardmove;
	if (ent->client->forced_rightmove) command->rightmove = ent->client->forced_rightmove;
	if (Q3_ScriptLockedYaw(ent, &yaw)) command->angles[YAW] = ANGLE2SHORT(yaw) - ent->client->ps.delta_angles[YAW];
	forced = scriptActors[ent->s.number].forcedPowers;
	if (forced & (1u << FP_GRIP)) command->buttons |= BUTTON_FORCEGRIP;
	if (forced & (1u << FP_LIGHTNING)) command->buttons |= BUTTON_FORCE_LIGHTNING;
	if (forced & (1u << FP_DRAIN)) command->buttons |= BUTTON_FORCE_DRAIN;
	if (forced & (1u << FP_SABERTHROW)) command->buttons |= BUTTON_ALT_ATTACK;
	if (ent->client->scriptWeaponsLocked)
	{
		command->weapon = ent->client->ps.weapon;
		command->buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK);
		if (command->generic_cmd == GENCMD_SABERSWITCH || command->generic_cmd == GENCMD_SABERATTACKCYCLE) command->generic_cmd = 0;
	}
}

/*
============
Q3_SetWeapon 
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: const char *wp_name
============
*/
extern void ChangeWeapon( gentity_t *ent, int newWeapon );
//[CoOp]
int SpawnWeapons;		//used to set default weapons for spawn when using ICARUS scripts.
qboolean UseSpawnWeapons; //Indicates if SpawnWeapons is to be used.
//used to set default forcepowers for spawn when using ICARUS scripts.
int SpawnForcePowerLevels[NUM_FORCE_POWERS];
qboolean UseSpawnForcePowers; //Indicates if SpawnForcePowers is to be used.
void InitSpawnScriptValues(void)
{//initialize the spawn values used to override the defaults used by spawns
	//for ICARUS scripts
	int i;

	UseSpawnWeapons = qfalse;
	SpawnWeapons = 0;

	UseSpawnForcePowers = qfalse;
	for(i = 0; i< NUM_FORCE_POWERS; i++)
	{
		SpawnForcePowerLevels[i] = 0;
	}
}


void SetSpawnWeapon( int weap )
{
	if(weap == WP_NONE)
	{//reset SpawnWeapons
		SpawnWeapons = WP_NONE;
	}
	else
	{//add weapon
		SpawnWeapons |= (1 << weap);
	}
	UseSpawnWeapons = qtrue;
}

//[VisualWeapons]
qboolean OBP_AllPlayersHaveClientPlugin(void);
//[/VisualWeapons]
void G_SetWeapon( gentity_t *self, int wp )
{
	gitem_t		*item;
	qboolean	hadWeapon = qfalse;
	
	if ( !self->client )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetWeapon: '%s' is not a player/NPC!\n", self->targetname );
		return;
	}

	// Do not let JK2/JA SP scripts force the real player's weapon/loadout.
	// This catches both Q3_SetWeapon() and any future direct G_SetWeapon() callers.
	if ( Q3_PreserveProfileLoadoutForSPPlayer( self ) )
	{
		return;
	}

	if (wp != WP_NONE && CampaignWeaponPlayer(self)) {
		self->NPC->aiFlags |= NPCAI_MATCHPLAYERWEAPON;
		G_CampaignPlayerWeapon(self, qfalse);
		return;
	}

    if (wp == WP_SABER && !G_CampaignPlayerSaberAllowed(self)) {
        G_CampaignRestrictPlayerSaber(self);
        return;
    }

	if ( self->NPC )
	{//since a script sets a weapon, we presume we don't want to auto-match the player's weapon anymore
		self->NPC->aiFlags &= ~NPCAI_MATCHPLAYERWEAPON;
	}

	if(wp == WP_NONE)
	{//no weapon
		const int previousWeapons = self->client->ps.stats[STAT_WEAPONS];
		self->client->ps.weapon = WP_NONE;
		//RAFIXME - need to impliment this?
		//G_RemoveWeaponModels( self );
		if ( self->s.number < MAX_CLIENTS )
		{//make sure the cgame-side knows this
			//RAFIXME - need to impliment this?
			//CG_ChangeWeapon( wp );
			self->client->ps.weapon = WP_MELEE;
			self->client->ps.stats[STAT_WEAPONS] = WP_MELEE;	//remove all the player's weapons.
			SetSpawnWeapon(WP_MELEE);
		} else {
			self->client->ps.weapon = WP_NONE;
			self->client->ps.stats[STAT_WEAPONS] = WP_NONE; // remove all the npc's weapons.
			SetSpawnWeapon(WP_NONE);
		}
		/* Player doubles must also clear cgame's cached holstered inventory. */
		if ((!G_CampaignPlayerSaberAllowed(self) || CampaignWeaponPlayer(self)) &&
			previousWeapons != self->client->ps.stats[STAT_WEAPONS])
		{
			G_AddEvent(self, EV_WEAPINVCHANGE, self->client->ps.stats[STAT_WEAPONS]);
		}
		G_CampaignPlayerWeapon(self, qfalse);
		return;
	}

	item = BG_FindItemForWeapon( (weapon_t) wp);
	RegisterItem( item );	//make sure the weapon is cached in case this runs at startup

	if ( self->client->ps.stats[STAT_WEAPONS]&( 1 << wp ) )
	{
		hadWeapon = qtrue;
	}
	if ( self->NPC )
	{//Should NPCs have only 1 weapon at a time?
		self->client->ps.stats[STAT_WEAPONS] = ( 1 << wp );
		self->client->ps.ammo[weaponData[wp].ammoIndex] = 999;

		ChangeWeapon( self, wp );
		self->client->ps.weapon = wp;
		self->client->ps.weaponstate = WEAPON_READY;//WEAPON_RAISING;
		G_AddEvent( self, EV_GENERAL_SOUND, G_SoundIndex( "sound/weapons/change.wav" ));
	}
	else
	{
		self->client->ps.stats[STAT_WEAPONS] |= ( 1 << wp );
		self->client->ps.ammo[weaponData[wp].ammoIndex] = ammoData[weaponData[wp].ammoIndex].max;

		G_AddEvent( self, EV_ITEM_PICKUP, (item - bg_itemlist) );
		//force it to change
		//RAFIXME - need to impliment this?
		//CG_ChangeWeapon( wp );
		G_AddEvent( self, EV_GENERAL_SOUND, G_SoundIndex( "sound/weapons/change.wav" ));

		//also set things up so players respawn with the these weapons.
		SetSpawnWeapon(wp);
		
		//force a switch to this weapon as well (for start game scripts.)
		self->client->ps.weapon = wp;
	}
	//RAFIXME - need to impliment this?
	//G_RemoveWeaponModels( self );

	//[VisualWeapons]
	if(!hadWeapon)
	{
		//update the weapon stats for this player since they have changed.
		if(OBP_AllPlayersHaveClientPlugin())
		{//don't send the weapon updates if someone isn't able to process this new event type (IE anyone without
			//the OBP client plugin)
			G_AddEvent(self, EV_WEAPINVCHANGE, self->client->ps.stats[STAT_WEAPONS]);
		}
	}
	//[/VisualWeapons]

	if ( wp == WP_SABER )
	{
		if ( !hadWeapon )
		{
			WP_SaberInitBladeData( self );
		}
		//RAFIXME - need to impliment this?
		//WP_SaberAddG2SaberModels( self );
	}
	else
	{
		//RAFIXME - need to impliment this?
		//G_CreateG2AttachedWeaponModel( self, weaponData[wp].weaponMdl, self->handRBolt, 0 );
	}
}
//[/CoOp]
static void Q3_SetWeapon (int entID, const char *wp_name)
{
	gentity_t	*ent  = &g_entities[entID];
	int		wp = GetIDForString( WPTable, wp_name );

	//[CoOp]
	if (wp == -1)
	{//unknown weapon
		G_Printf("Unknown weapon %s in Q3_SetWeapon\n", wp_name);
		wp = WP_NONE;
	}

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetWeapon: invalid entID %d\n", entID);
		return;
	}

	if ( !ent->client )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetWeapon: '%s' is not a player/NPC!\n", ent->targetname );
		return;
	}

	if ( Q3_PreserveProfileLoadoutForSPPlayer( ent ) )
	{
		return;
	}

	if ( ent->NPC )
	{//since a script sets a weapon, we presume we don't want to auto-match the player's weapon anymore
		ent->NPC->aiFlags &= ~NPCAI_MATCHPLAYERWEAPON;
	}

	//account for the "drop" weapon command
	if(!Q_stricmp("drop", wp_name))
	{//no weapon, drop it
		TossClientItems( ent );
		ent->client->ps.weapon = WP_NONE;
		G_CampaignPlayerWeapon(ent, qfalse);
		return;
	}
	
	G_SetWeapon(ent, wp);
	//ent->client->ps.stats[STAT_WEAPONS] = (1<<wp);
	//ChangeWeapon( ent, wp );
	//[/CoOp]
}

/*
============
Q3_SetItem 
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: const char *wp_name
============
*/
static void Q3_SetItem (int entID, const char *item_name)
{ //rww - unused in mp
	G_DebugPrint( WL_WARNING, "Q3_SetItem: NOT SUPPORTED IN MP\n");
	return;
}



/*
============
Q3_SetWalkSpeed 
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: int int_data
============
*/
static void Q3_SetWalkSpeed (int entID, int int_data)
{
	gentity_t	*self  = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetWalkSpeed: invalid entID %d\n", entID);
		return;
	}
	
	if ( !self->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetWalkSpeed: '%s' is not an NPC!\n", self->targetname );
		return;
	}

	if(int_data == 0)
	{
		self->NPC->stats.walkSpeed = self->client->ps.speed = 1;
	}

	self->NPC->stats.walkSpeed = self->client->ps.speed = int_data;
}


/*
============
Q3_SetRunSpeed 
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: int int_data
============
*/
static void Q3_SetRunSpeed (int entID, int int_data)
{
	gentity_t	*self  = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetRunSpeed: invalid entID %d\n", entID);
		return;
	}
	
	if ( !self->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetRunSpeed: '%s' is not an NPC!\n", self->targetname );
		return;
	}

	if(int_data == 0)
	{
		self->NPC->stats.runSpeed = self->client->ps.speed = 1;
	}

	self->NPC->stats.runSpeed = self->client->ps.speed = int_data;
}


/*
============
Q3_SetYawSpeed 
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: float float_data
============
*/
//[CoOp]
//[SuperDindon]
static void Q3_SetYawSpeed (int entID, float data)
//static void Q3_SetYawSpeed (int entID, float float_data)
{
	//G_DebugPrint( WL_WARNING, "Q3_SetYawSpeed: NOT SUPPORTED IN MP\n");
	SET_NPCSTAT(yawSpeed);
//[/CoOp]
//[/SuperDindon]
	return;
}


/*
============
Q3_SetAggression
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: int int_data
============
*/
//[CoOp]
//[SuperDindon]
static void Q3_SetAggression(int entID, int data)
{
	//G_DebugPrint( WL_WARNING, "Q3_SetAggression: NOT SUPPORTED IN MP\n");
	SET_NPCSTAT(aggression);
//[/CoOp]
//[/SuperDindon]
	return;
}


/*
============
Q3_SetAim
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: int int_data
============
*/
//[CoOp]
//[SuperDindon]
static void Q3_SetAim(int entID, int data)
{
	//G_DebugPrint( WL_WARNING, "Q3_SetAim: NOT SUPPORTED IN MP\n");
	SET_NPCSTAT(aim);
//[/CoOp]
//[/SuperDindon]
	return;
}


/*
============
Q3_SetFriction
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: int int_data
============
*/
static void Q3_SetFriction(int entID, int int_data)
{
	gentity_t	*self  = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetFriction: invalid entID %d\n", entID);
		return;
	}
	
	if ( !self->client )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetFriction: '%s' is not an NPC/player!\n", self->targetname );
		return;
	}

	G_DebugPrint( WL_WARNING, "Q3_SetFriction currently unsupported in MP\n");
//	self->client->ps.friction = int_data;
}


/*
============
Q3_SetGravity
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: float float_data
============
*/
static void Q3_SetGravity(int entID, float float_data)
{
	gentity_t	*self  = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetGravity: invalid entID %d\n", entID);
		return;
	}
	
	if ( !self->client )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetGravity: '%s' is not an NPC/player!\n", self->targetname );
		return;
	}

	//FIXME: what if we want to return them to normal global gravity?
	if ( self->NPC )
	{
		self->NPC->aiFlags |= NPCAI_CUSTOM_GRAVITY;
	}
	self->client->ps.gravity = float_data;
}


/*
============
Q3_SetWait
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: float float_data
============
*/
static void Q3_SetWait(int entID, float float_data)
{
	gentity_t	*self  = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetWait: invalid entID %d\n", entID);
		return;
	}
	
	self->wait = float_data;
}


//[CoOp]
//[SuperDindon]
static void Q3_SetShotSpacing(int entID, int data)
{
	//G_DebugPrint( WL_WARNING, "Q3_SetShotSpacing: NOT SUPPORTED IN MP\n");
	SET_NPC(burstSpacing);
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetFollowDist
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: float float_data
============
*/
//[CoOp]
//[SuperDindon]
static void Q3_SetFollowDist(int entID, float data)
{
	//G_DebugPrint( WL_WARNING, "Q3_SetFollowDist: NOT SUPPORTED IN MP\n");
	SET_NPC(followDist);
//[/CoOp]
//[/SuperDindon]
	return;
}


/*
============
Q3_SetScale
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: float float_data
============
*/
static void Q3_SetScale(int entID, float float_data)
{
	gentity_t	*self  = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetScale: invalid entID %d\n", entID);
		return;
	}
	
	if (self->client)
	{
		//[Asteroids]
		if ( float_data < 0 )
		{
			self->client->ps.iModelScale = float_data;
		}
		else
		{
			self->client->ps.iModelScale = float_data*100.0f;
		}
		//[/Asteroids]
	}
	else
	{
		//[Asteroids]
		if ( float_data < 0 )
		{
			self->s.iModelScale = float_data;
		}
		else
		{
			self->s.iModelScale = float_data*100.0f;
		}
		//[/Asteroids]
	}
}

/*
============
Q3_GameSideCheckStringCounterIncrement
  Description	: 
  Return type	: static float 
  Argument		: const char *string
============
*/
static float Q3_GameSideCheckStringCounterIncrement( const char *string )
{
	char	*numString;
	float	val = 0.0f;

	if ( string[0] == '+' )
	{//We want to increment whatever the value is by whatever follows the +
		if ( string[1] )
		{
			numString = (char *)&string[1];
			val = atof( numString );
		}
	}
	else if ( string[0] == '-' )
	{//we want to decrement
		if ( string[1] )
		{
			numString = (char *)&string[1];
			val = atof( numString ) * -1;
		}
	}

	return val;
}

/*
============
Q3_SetCount
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: const char *data
============
*/
static void Q3_SetCount(int entID, const char *data)
{
	gentity_t	*self  = &g_entities[entID];
	float		val = 0.0f;

	//FIXME: use FOFS() stuff here to make a generic entity field setting?
	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetCount: invalid entID %d\n", entID);
		return;
	}
	
	if ( (val = Q3_GameSideCheckStringCounterIncrement( data )) )
	{
		self->count += (int)(val);
	}
	else
	{
		self->count = atoi((char *) data);
	}
}


/*
============
Q3_SetTargetName 
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: const char *targetname
============
*/
static void Q3_SetTargetName (int entID, const char *targetname)
{
	gentity_t	*self  = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetTargetName: invalid entID %d\n", entID);
		return;
	}

	if(!Q_stricmp("NULL", ((char *)targetname)))
	{
		self->targetname = NULL;
	}
	else
	{
		self->targetname = G_NewString( targetname );
	}
}


/*
============
Q3_SetTarget 
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: const char *target
============
*/
static void Q3_SetTarget (int entID, const char *target)
{
	gentity_t	*self  = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetTarget: invalid entID %d\n", entID);
		return;
	}

	if(!Q_stricmp("NULL", ((char *)target)))
	{
		self->target = NULL;
	}
	else
	{
		self->target = G_NewString( target );
	}
}

/*
============
Q3_SetTarget2
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: const char *target
============
*/
static void Q3_SetTarget2 (int entID, const char *target2)
{
	gentity_t *self = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetTarget2: invalid entID %d\n", entID);
		return;
	}

	if(!Q_stricmp("NULL", ((char *)target2)))
	{
		self->target2 = NULL;
	}
	else
	{
		self->target2 = G_NewString( target2 );
	}
}
/*
============
Q3_SetRemoveTarget 
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: const char *target
============
*/
static void Q3_SetRemoveTarget(int entID, const char *target)
{
	g_entities[entID].target3 = (!target || !Q_stricmp(target, "null") || !Q_stricmp(target, "none")) ? NULL : G_NewString(target);
}


/*
============
Q3_SetPainTarget 
  Description	: 
  Return type	: void 
  Argument		: int entID
  Argument		: const char *targetname
============
*/
static void Q3_SetPainTarget (int entID, const char *targetname)
{
	gentity_t *self = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetPainTarget: invalid entID %d\n", entID);
		return;
	}

	if(Q_stricmp("NULL", ((char *)targetname)) == 0)
	{
		self->paintarget = NULL;
	}
	else
	{
		self->paintarget = G_NewString((char *)targetname);
	}
}

/*
============
Q3_SetFullName 
  Description	: 
  Return type	: static void 
  Argument		: int entID
  Argument		: const char *fullName
============
*/
static void Q3_SetFullName (int entID, const char *fullName)
{
	gentity_t	*self  = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetFullName: invalid entID %d\n", entID);
		return;
	}

	if(!Q_stricmp("NULL", ((char *)fullName)))
	{
		self->fullName = NULL;
	}
	else
	{
		self->fullName = G_NewString( fullName );
	}
}

static void Q3_SetMusicState( const char *dms )
{
	//[dynamicMusic]
	int newDMS = GetIDForString( DMSTable, dms );
	if ( newDMS != -1 && DMSData.valid)
	{
		SetDMSState(newDMS);
	}
	//G_DebugPrint( WL_WARNING, "Q3_SetMusicState: NOT SUPPORTED IN MP\n");
	//return;
	//[/dynamicMusic]
}


//[CoOp]
void SetSpawnForcePower( int forcePower, int forceLevel )
{//sets a new force power level for the default force powers for the clients in CoOp.
	SpawnForcePowerLevels[forcePower] = forceLevel;
	UseSpawnForcePowers = qtrue;
}
//[/CoOp]

static void Q3_SetForcePowerLevel ( int entID, int forcePower, int forceLevel )
{
//[CoOp]
	gentity_t	*self;

	if ( forcePower < FP_FIRST || forcePower >= NUM_FORCE_POWERS )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetForcePowerLevel: Force Power index %d out of range (%d-%d)\n", forcePower, FP_FIRST, (NUM_FORCE_POWERS-1) );
		return;
	}

	if ( forceLevel < 0 || forceLevel >= NUM_FORCE_POWER_LEVELS )
	{
		if ( forcePower != FP_SABER_OFFENSE || forceLevel >= SS_NUM_SABER_STYLES )
		{
			G_DebugPrint( WL_ERROR, "Q3_SetForcePowerLevel: Force power setting %d out of range (0-3)\n", forceLevel );
			return;
		}
	}

	self  = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetForcePowerLevel: invalid entID %d\n", entID);
		return;
	}

	if ( !self->client )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetForcePowerLevel: ent %s is not a player or NPC\n", self->targetname );
		return;
	}

	if ( Q3_PreserveProfileLoadoutForSPPlayer( self ) )
	{
		return;
	}

	if (forcePower == FP_SABER_OFFENSE && G_CampaignPlayerWeapon(self, qfalse)) return;

    if (forcePower == FP_SABER_OFFENSE && !G_CampaignPlayerSaberAllowed(self)) {
        G_CampaignRestrictPlayerSaber(self);
        return;
    }

	self->client->ps.fd.forcePowerLevel[forcePower] = forceLevel;
	if ( forceLevel )
	{
		self->client->ps.fd.forcePowersKnown |= ( 1 << forcePower );
	}
	else
	{
		self->client->ps.fd.forcePowersKnown &= ~( 1 << forcePower );
	}

	if(!self->NPC)
	{//this is the player, set default spawn force levels.
		SetSpawnForcePower(forcePower, forceLevel);
	}

	//G_DebugPrint( WL_WARNING, "Q3_SetForcePowerLevel: NOT SUPPORTED IN MP\n");
//[/CoOp]
	return;
}
/*
============
Q3_SetParm
  Description	: 
  Return type	: void 
  Argument		: int entID
  Argument		: int parmNum
  Argument		: const char *parmValue
============
*/
void Q3_SetParm (int entID, int parmNum, const char *parmValue)
{
	gentity_t	*ent = &g_entities[entID];
	float		val;

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetParm: invalid entID %d\n", entID);
		return;
	}

	if ( parmNum < 0 || parmNum >= MAX_PARMS )
	{
		G_DebugPrint( WL_WARNING, "SET_PARM: parmNum %d out of range!\n", parmNum );
		return;
	}

	if( !ent->parms )
	{
		ent->parms = (parms_t *)G_Alloc( sizeof(parms_t) );
		memset( ent->parms, 0, sizeof(parms_t) );
	}

	if ( (val = Q3_GameSideCheckStringCounterIncrement( parmValue )) )
	{
		val += atof( ent->parms->parm[parmNum] );
		Com_sprintf( ent->parms->parm[parmNum], sizeof(ent->parms->parm[parmNum]), "%f", val );
	}
	else
	{//Just copy the string
		//copy only 16 characters
		strncpy( ent->parms->parm[parmNum], parmValue, sizeof(ent->parms->parm[0]) );
		//set the last charcter to null in case we had to truncate their passed string
		if ( ent->parms->parm[parmNum][sizeof(ent->parms->parm[0]) - 1] != 0 )
		{//Tried to set a string that is too long
			ent->parms->parm[parmNum][sizeof(ent->parms->parm[0]) - 1] = 0;
			G_DebugPrint( WL_WARNING, "SET_PARM: parm%d string too long, truncated to '%s'!\n", parmNum, ent->parms->parm[parmNum] );
		}
	}
}



/*
=============
Q3_SetCaptureGoal

Sets the capture spot goal of an entity
=============
*/
static void Q3_SetCaptureGoal( int entID, const char *name )
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetCaptureGoal: NOT SUPPORTED IN MP\n");
	gentity_t	*ent  = &g_entities[ entID ];
	vec3_t		goalPos;

	if ( !ent->health )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetNavGoal: tried to set a navgoal (\"%s\") on a corpse! \"%s\"\n", name, ent->script_targetname );
		return;
	}
	if ( !ent->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetNavGoal: tried to set a navgoal (\"%s\") on a non-NPC: \"%s\"\n", name, ent->script_targetname );
		return;
	}
	if ( !ent->NPC->tempGoal )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetNavGoal: tried to set a navgoal (\"%s\") on a dead NPC: \"%s\"\n", name, ent->script_targetname );
		return;
	}
	if ( !ent->NPC->tempGoal->inuse )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetNavGoal: NPC's (\"%s\") navgoal is freed: \"%s\"\n", name, ent->script_targetname );
		return;
	}
	if( Q_stricmp( "null", name) == 0
		|| Q_stricmp( "NULL", name) == 0 )
	{
		ent->NPC->captureGoal = NULL;
		//trap_ICARUS_TaskIDComplete( ent, TID_MOVE_NAV );
		return;
	}
	else
	{
		//Get the position of the goal
		if ( TAG_GetOrigin2( NULL, name, goalPos ) == qfalse )
		{
			gentity_t	*targ = G_Find(NULL, FOFS(targetname), (char*)name);
			if ( !targ )
			{
				G_DebugPrint( WL_ERROR, "Q3_SetNavGoal: can't find CAPTUREGOAL \"%s\"\n", name );
				return;
			}
			else
			{
				ent->NPC->captureGoal = targ;
				//ent->NPC->goalRadius = sqrt(ent->r.maxs[0]+ent->r.maxs[0]) + sqrt(targ->r.maxs[0]+targ->r.maxs[0]);
				//ent->NPC->aiFlags &= ~NPCAI_TOUCHED_GOAL;
			}
		}
		else
		{
			//int	goalRadius = TAG_GetRadius( NULL, name );
			//NPC_SetMoveGoal( ent, goalPos, goalRadius, qtrue, -1, NULL );
			//We know we want to clear the lastWaypoint here
			ent->NPC->captureGoal->lastWaypoint = WAYPOINT_NONE;
			//ent->NPC->aiFlags &= ~NPCAI_TOUCHED_GOAL;
	#ifdef _DEBUG
			//this is *only* for debugging navigation
			//ent->NPC->tempGoal->target = G_NewString( name );
	#endif// _DEBUG
		return;
		}
	}
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
=============
Q3_SetEvent

?
=============
*/
static void Q3_SetEvent( int entID, const char *event_name )
{ //rwwFIXMEFIXME: Use in MP?
	G_DebugPrint( WL_WARNING, "Q3_SetEvent: NOT SUPPORTED IN MP (may be in future, ask if needed)\n");
	return;
}

//[CoOp]
//[SuperDindon]
#define SET_ENT(s) gentity_t	*ent = &g_entities[entID];\
	ent->s = data;
//[/CoOp]
//[/SuperDindon]
/*
============
Q3_SetIgnorePain

?
============
*/
//[CoOp]
static void Q3_SetIgnorePain( int entID, qboolean data)
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetIgnorePain: invalid entID %d\n", entID);
		return;
	}
	
	if ( !ent->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetIgnorePain: '%s' is not an NPC!\n", ent->targetname );
		return;
	}

	ent->NPC->ignorePain = data;
}

/* basejka code
static void Q3_SetIgnorePain( int entID, qboolean data)
{
	G_DebugPrint( WL_WARNING, "Q3_SetIgnorePain: NOT SUPPORTED IN MP\n");
	return;
}
*/
//[/CoOp]

/*
============
Q3_SetIgnoreEnemies

?
============
*/
static void Q3_SetIgnoreEnemies( int entID, qboolean data)
{
	
	//[CoOp]
	//reenabling the IGNORE_ENEMIES flag
	gentity_t *ent = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetIgnoreEnemies: invalid entID %d\n", entID);
		return;
	}
	
	if ( !ent->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetIgnoreEnemies: '%s' is not an NPC!\n", ent->targetname );
		return;
	}

	if(data)
		ent->NPC->scriptFlags |= SCF_IGNORE_ENEMIES;
	else
		ent->NPC->scriptFlags &= ~SCF_IGNORE_ENEMIES;

	//G_DebugPrint( WL_WARNING, "Q3_SetIgnoreEnemies0: NOT SUPPORTED IN MP\n");
	//[/CoOp]


	/*
	if (data)
		g_entities[entID].r.svFlags |= SVF_IGNORE_ENEMIES;
	else
		g_entities[entID].r.svFlags &= ~SVF_IGNORE_ENEMIES;
	return;
	*/
}

/*
============
Q3_SetIgnoreAlerts

?
============
*/
static void Q3_SetIgnoreAlerts( int entID, qboolean data)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetIgnoreAlerts: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetIgnoreAlerts: invalid entID %d\n", entID);
		return;
	}
	
	if ( !ent->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetIgnoreAlerts: '%s' is not an NPC!\n", ent->targetname );
		return;
	}

	if (data)
		ent->NPC->scriptFlags |= SCF_IGNORE_ALERTS;
	else
		ent->NPC->scriptFlags &= ~SCF_IGNORE_ALERTS;
//[/CoOp]
//[/SuperDindon]
	return;
}


/*
============
Q3_SetNoTarget

?
============
*/
static void Q3_SetNoTarget( int entID, qboolean data)
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetNoTarget: invalid entID %d\n", entID);
		return;
	}

	if(data)
		ent->flags |= FL_NOTARGET;
	else
		ent->flags &= ~FL_NOTARGET;
}

/*
============
Q3_SetDontShoot

?
============
*/
static void Q3_SetDontShoot( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetDontShoot: invalid entID %d\n", entID);
		return;
	}

	if (add)
		ent->flags |= FL_DONT_SHOOT;
	else
		ent->flags &= ~FL_DONT_SHOOT;
	//G_DebugPrint( WL_WARNING, "Q3_SetDontShoot: NOT SUPPORTED IN MP\n");
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetDontFire

?
============
*/
static void Q3_SetDontFire( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetDontFire: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetDontFire: invalid entID %d\n", entID);
		return;
	}
	
	if ( !ent->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetDontFire: '%s' is not an NPC!\n", ent->targetname );
		return;
	}

	if (add)
		ent->NPC->scriptFlags |= SCF_DONT_FIRE;
	else
		ent->NPC->scriptFlags &= ~SCF_DONT_FIRE;
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetFireWeapon

?
============
*/
static void Q3_SetFireWeapon(int entID, qboolean add)
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_FireWeapon: invalid entID %d\n", entID);
		return;
	}
	
	if ( !ent->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetFireWeapon: '%s' is not an NPC!\n", ent->targetname );
		return;
	}

	if(add)
	{
		ent->NPC->scriptFlags |= SCF_FIRE_WEAPON;
	}
	else
	{
		ent->NPC->scriptFlags &= ~SCF_FIRE_WEAPON;
	}
}

/*
============
Q3_SetFireWeapon

?
============
*/
/*static void Q3_SetFireWeapon(int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetFireWeapon: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->client || !ent->NPC)
		return;

	//CoopMod FIXME?!!?
	if (add)
	{
		if (ent->NPC->scriptFlags & SCF_ALT_FIRE)
		{
			ent->client->ps.eventSequence = EV_ALT_FIRE;
			ent->client->ps.weaponstate = WEAPON_FIRING;
			ent->client->ps.eFlags |= EF_ALT_FIRING;
		}
		else
		{
			ent->client->ps.eventSequence = EV_FIRE_WEAPON;
			ent->client->ps.weaponstate = WEAPON_FIRING;
			ent->client->ps.eFlags |= EF_FIRING;
		}
	}
	else
	{
		if (ent->client->ps.eventSequence == EV_ALT_FIRE || ent->client->ps.eventSequence == EV_FIRE_WEAPON)
			ent->client->ps.eventSequence = EV_NONE;

		if (ent->client->ps.weaponstate == WEAPON_FIRING)
			ent->client->ps.weaponstate = WEAPON_READY;

		ent->client->ps.eFlags &= ~EF_ALT_FIRING;
		ent->client->ps.eFlags &= ~EF_FIRING;
	}
//[/CoOp]
//[/SuperDindon]
	return;
}*/


//[CoOp]
//[SPPortCompleted]
/*
============
Q3_SetSafeRemove

If true, NPC will remove itself once player is not in PVS
============
*/
static void Q3_SetSafeRemove(int entID, qboolean add)
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetSafeRemove: invalid entID %d\n", entID);
		return;
	}
	
	if ( !ent->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetSafeRemove: '%s' is not an NPC!\n", ent->targetname );
		return;
	}

	if(add)
	{
		ent->NPC->scriptFlags |= SCF_SAFE_REMOVE;
	}
	else
	{
		ent->NPC->scriptFlags &= ~SCF_SAFE_REMOVE;
	}
}
//[/SPPortCompleted]
//[/CoOp]


/*
============
Q3_SetInactive

?
============
*/
static void Q3_SetInactive(int entID, qboolean add)
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetInactive: invalid entID %d\n", entID);
		return;
	}
	
	if(add)
	{
		ent->flags |= FL_INACTIVE;
	}
	else
	{
		ent->flags &= ~FL_INACTIVE;
	}
}

/*
============
Q3_SetFuncUsableVisible

?
============
*/
static void Q3_SetFuncUsableVisible(int entID, qboolean visible )
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetFuncUsableVisible: invalid entID %d\n", entID);
		return;
	}
	
	// Yeah, I know that this doesn't even do half of what the func_usable use code does, but if I've got two things on top of each other...and only
	//	one is visible at a time....and neither can ever be used......and finally, the shader on it has the shader_anim stuff going on....It doesn't seem
	//	like I can easily use the other version without nasty side effects.
	if( visible )
	{
		if (G_CampaignPrivateCheckpointPlayer(ent)) G_CampaignSetPrivateCheckpointNoClient(ent, qfalse);
		else ent->r.svFlags &= ~SVF_NOCLIENT;
		ent->s.eFlags &= ~EF_NODRAW;
	}
	else
	{
		if (G_CampaignPrivateCheckpointPlayer(ent)) G_CampaignSetPrivateCheckpointNoClient(ent, qtrue);
		else ent->r.svFlags |= SVF_NOCLIENT;
		ent->s.eFlags |= EF_NODRAW;
	}
}

/*
============
Q3_SetLockedEnemy

?
============
*/
static void Q3_SetLockedEnemy(int entID, qboolean locked)
{
	gNPC_t *npc = g_entities[entID].NPC;
	if (!npc) return;
	if (locked) npc->aiFlags |= NPCAI_LOCKEDENEMY;
	else npc->aiFlags &= ~NPCAI_LOCKEDENEMY;
}

char cinematicSkipScript[1024];

/*
============
Q3_SetCinematicSkipScript

============
*/
static void Q3_SetCinematicSkipScript( char *scriptname )
{
	//[CoOp]
	if(Q_stricmp("none", scriptname) == 0 || Q_stricmp("NULL", scriptname) == 0)
	{
		cinematicSkipScript[0] = 0;
	}
	else
	{
		Q_strncpyz(cinematicSkipScript,scriptname,sizeof(cinematicSkipScript));
	}
	//G_DebugPrint( WL_WARNING, "Q3_SetCinematicSkipScript: NOT SUPPORTED IN MP\n");
	//return;
	//[/CoOp]
}

/*
============
Q3_SetNoMindTrick

?
============
*/
static void Q3_SetNoMindTrick( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetNoMindTrick: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
		ent->NPC->scriptFlags |= SCF_NO_MIND_TRICK;
	else
		ent->NPC->scriptFlags &= ~SCF_NO_MIND_TRICK;
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetCrouched

?
============
*/
static void Q3_SetCrouched( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetCrouched: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
		ent->NPC->scriptFlags |= SCF_CROUCHED;
	else
		ent->NPC->scriptFlags &= ~SCF_CROUCHED;
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetWalking

?
============
*/
static void Q3_SetWalking( int entID, qboolean add)
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetWalking: invalid entID %d\n", entID);
		return;
	}

	if ( !ent->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetWalking: '%s' is not an NPC!\n", ent->targetname );
		return;
	}

	if(add)
	{
		ent->NPC->scriptFlags |= SCF_WALKING;
	}
	else
	{
		ent->NPC->scriptFlags &= ~SCF_WALKING;
	}
	return;
}

/*
============
Q3_SetRunning

?
============
*/
static void Q3_SetRunning( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetRunning: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
	{
		ent->NPC->scriptFlags |= SCF_RUNNING;
		ent->NPC->scriptFlags &= ~SCF_WALKING;
	}
	else
		ent->NPC->scriptFlags &= ~SCF_RUNNING;
//[CoOp]
//[SuperDindon]
	return;
}

/*
============
Q3_SetForcedMarch

?
============
*/
static void Q3_SetForcedMarch( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetForcedMarch: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
	{
		ent->NPC->scriptFlags |= SCF_FORCED_MARCH;
		ent->NPC->scriptFlags &= ~SCF_RUNNING;
		ent->NPC->scriptFlags &= ~SCF_WALKING;
	}
	else
		ent->NPC->scriptFlags &= ~SCF_FORCED_MARCH;
//[/CoOp]
//[/SuperDindon]
	return;
}
/*
============
Q3_SetChaseEnemies

indicates whether the npc should chase after an enemy 
============
*/
static void Q3_SetChaseEnemies( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetChaseEnemies: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
		ent->NPC->scriptFlags |= SCF_CHASE_ENEMIES;
	else
		ent->NPC->scriptFlags &= ~SCF_CHASE_ENEMIES;
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetLookForEnemies

if set npc will be on the look out for potential enemies
if not set, npc will ignore enemies
============
*/
static void Q3_SetLookForEnemies( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetLookForEnemies: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
		ent->NPC->scriptFlags |= SCF_LOOK_FOR_ENEMIES;
	else
		ent->NPC->scriptFlags &= ~SCF_LOOK_FOR_ENEMIES;
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetFaceMoveDir

============
*/
static void Q3_SetFaceMoveDir( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetFaceMoveDir: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
		ent->NPC->scriptFlags |= SCF_FACE_MOVE_DIR;
	else
		ent->NPC->scriptFlags &= ~SCF_FACE_MOVE_DIR;
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetAltFire

?
============
*/
static void Q3_SetAltFire( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetAltFire: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
		ent->NPC->scriptFlags |= SCF_ALT_FIRE;
	else
		ent->NPC->scriptFlags &= ~SCF_ALT_FIRE;
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetDontFlee

?
============
*/
static void Q3_SetDontFlee( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetDontFlee: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
		ent->NPC->scriptFlags |= SCF_DONT_FLEE;
	else
		ent->NPC->scriptFlags &= ~SCF_DONT_FLEE;
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetNoResponse

?
============
*/
static void Q3_SetNoResponse( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetNoResponse: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
		ent->NPC->scriptFlags |= SCF_NO_RESPONSE;
	else
		ent->NPC->scriptFlags &= ~SCF_NO_RESPONSE;
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetCombatTalk

?
============
*/
static void Q3_SetCombatTalk( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetCombatTalk: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
		ent->NPC->scriptFlags |= SCF_NO_COMBAT_TALK;
	else
		ent->NPC->scriptFlags &= ~SCF_NO_COMBAT_TALK;
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetAlertTalk

?
============
*/
static void Q3_SetAlertTalk( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetAlertTalk: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
		ent->NPC->scriptFlags |= SCF_NO_ALERT_TALK;
	else
		ent->NPC->scriptFlags &= ~SCF_NO_ALERT_TALK;
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetUseCpNearest

?
============
*/
static void Q3_SetUseCpNearest( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetUseCpNearest: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
		ent->NPC->scriptFlags |= SCF_USE_CP_NEAREST;
	else
		ent->NPC->scriptFlags &= ~SCF_USE_CP_NEAREST;
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetNoForce

?
============
*/
static void Q3_SetNoForce( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetNoForce: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
		ent->NPC->scriptFlags |= SCF_NO_FORCE;
	else
		ent->NPC->scriptFlags &= ~SCF_NO_FORCE;
//[/CoOp]
//[/SuperDindon]
	return;
}

/*
============
Q3_SetNoAcrobatics

?
============
*/
static void Q3_SetNoAcrobatics( int entID, qboolean add)
{
//[CoOp]
//[SuperDindon]
	//G_DebugPrint( WL_WARNING, "Q3_SetNoAcrobatics: NOT SUPPORTED IN MP\n");
	gentity_t	*ent = &g_entities[entID];

	if (!ent->NPC)
		return;

	if (add)
		ent->NPC->scriptFlags |= SCF_NO_ACROBATICS;
	else
		ent->NPC->scriptFlags &= ~SCF_NO_ACROBATICS;
//[CoOp]
//[SuperDindon]
	return;
}

/*
============
Q3_SetUseSubtitles

?
============
*/
static void Q3_SetUseSubtitles(int entID, qboolean add)
{
	gNPC_t *npc = g_entities[entID].NPC;
	if (!npc) return;
	if (add) npc->scriptFlags |= SCF_USE_SUBTITLES;
	else npc->scriptFlags &= ~SCF_USE_SUBTITLES;
}

/*
============
Q3_SetNoFallToDeath

?
============
*/
static void Q3_SetNoFallToDeath( int entID, qboolean add)
{
	//[CoOp]
	//[SuperDindon]
	//reenabled this script ability.
	gentity_t	*ent  = &g_entities[entID];

	ent->noFallDamage = add;
	//G_DebugPrint( WL_WARNING, "Q3_SetNoFallToDeath: NOT SUPPORTED IN MP\n");
	//[/CoOp]
	return;
}

/*
============
Q3_SetDismemberable

?
============
*/
static void Q3_SetDismemberable(int entID, qboolean dismemberable)
{
	scriptActors[entID].changed |= ACTOR_DISMEMBER;
	scriptActors[entID].noDismember = !dismemberable;
}


/*
============
Q3_SetMoreLight

?
============
*/
static void Q3_SetMoreLight(int entID, qboolean add)
{
	gentity_t *ent = &g_entities[entID];
	if (ent->NPC) { if (add) ent->NPC->scriptFlags |= SCF_MORELIGHT; else ent->NPC->scriptFlags &= ~SCF_MORELIGHT; }
	scriptActors[entID].changed |= ACTOR_LIGHT; scriptActors[entID].light = add;
	ScriptActorSend(-1, ent, va("light %d", add));
}

/*
============
Q3_SetUndying

?
============
*/
static void Q3_SetUndying( int entID, qboolean undying)
{
	//[CoOp]
	//ported from SP
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetUndying: invalid entID %d\n", entID);
		return;
	}

	if(undying)
	{
		ent->flags |= FL_UNDYING;
	}
	else
	{
		ent->flags &= ~FL_UNDYING;
	}
	//G_DebugPrint( WL_WARNING, "Q3_SetUndying: NOT SUPPORTED IN MP\n");
	//return;
	//[/CoOp]
}

/*
============
Q3_SetInvincible

?
============
*/
//[CoOp]
static void Q3_SetInvincible( int entID, qboolean invincible)
{//racc - set invincibility for given entity
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetInvincible: invalid entID %d\n", entID);
		return;
	}

	if ( !Q_stricmp( "func_breakable", ent->classname ) )
	{
		if ( invincible )
		{
			ent->spawnflags |= 1;
		}
		else
		{
			ent->spawnflags &= ~1;
		}
		return;
	}
	
	if ( invincible )
	{
		ent->flags |= FL_GODMODE;
	}
	else
	{
		ent->flags &= ~FL_GODMODE;
	}
}

/* basejka code
static void Q3_SetInvincible( int entID, qboolean invincible)
{
	G_DebugPrint( WL_WARNING, "Q3_SetInvicible: NOT SUPPORTED IN MP\n");
	return;
}
*/
//[/CoOp]
/*
============
Q3_SetForceInvincible
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: qboolean forceInv
============
*/
static void Q3_SetForceInvincible(int entID, qboolean enabled)
{
	gentity_t *ent = &g_entities[entID];
	if (!ent->client) return;
	Q3_SetInvincible(entID, enabled);
	if (enabled) ent->client->ps.eFlags |= EF_INVULNERABLE;
	else ent->client->ps.eFlags &= ~EF_INVULNERABLE;
	ent->client->invulnerableTimer = enabled ? 0x7fffffff : 0;
}

/*
============
Q3_SetNoAvoid

?
============
*/
static void Q3_SetNoAvoid( int entID, qboolean noAvoid)
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetNoAvoid: invalid entID %d\n", entID);
		return;
	}

	if ( !ent->NPC )
	{
		G_DebugPrint( WL_ERROR, "Q3_SetNoAvoid: '%s' is not an NPC!\n", ent->targetname );
		return;
	}

	if(noAvoid)
	{
		ent->NPC->aiFlags |= NPCAI_NO_COLL_AVOID;
	}
	else
	{
		ent->NPC->aiFlags &= ~NPCAI_NO_COLL_AVOID;
	}
}

/*
============
SolidifyOwner
  Description	: 
  Return type	: void 
  Argument		: sharedEntity_t *self
============
*/
void SolidifyOwner( gentity_t *self )
{
	int oldContents;
	gentity_t *owner = &g_entities[self->r.ownerNum];

	self->nextthink = level.time + FRAMETIME;
	self->think = G_FreeEntity;

	if ( !owner || !owner->inuse )
	{
		return;
	}
	if (G_CampaignPrivateCheckpointPlayer(owner)) {
		if (!G_CampaignSetPrivateCheckpointSolid(owner, qtrue)) self->think = SolidifyOwner;
		else trap_ICARUS_TaskIDComplete(owner, TID_RESIZE);
		return;
	}

	oldContents = owner->r.contents;
	owner->r.contents = CONTENTS_BODY;
	if ( SpotWouldTelefrag2( owner, owner->r.currentOrigin ) )
	{
		owner->r.contents = oldContents;
		self->think = SolidifyOwner;
	}
	else
	{
		owner->clipmask |= CONTENTS_BODY;
		trap_LinkEntity(owner);
		trap_ICARUS_TaskIDComplete( owner, TID_RESIZE );
	}
}


/*
============
Q3_SetSolid

?
============
*/
static qboolean Q3_SetSolid( int entID, qboolean solid)
{
	gentity_t	*ent  = &g_entities[entID];
	
	if ( !ent || !ent->inuse )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetSolid: invalid entID %d\n", entID);
		return qtrue;
	}
	if (G_CampaignPrivateCheckpointPlayer(ent)) {
		if (G_CampaignSetPrivateCheckpointSolid(ent, solid)) return qtrue;
		gentity_t *solidifier = G_Spawn();
		solidifier->r.ownerNum = ent->s.number;
		solidifier->think = SolidifyOwner;
		solidifier->nextthink = level.time + FRAMETIME;
		return qfalse;
	}

	if ( solid )
	{//FIXME: Presumption
		int oldContents = ent->r.contents;
		ent->r.contents = CONTENTS_BODY;
		if ( SpotWouldTelefrag2( ent, ent->r.currentOrigin ) )
		{
			gentity_t *solidifier = G_Spawn();

			solidifier->r.ownerNum = ent->s.number;

			solidifier->think = SolidifyOwner;
			solidifier->nextthink = level.time + FRAMETIME;
			
			ent->r.contents = oldContents;
			return qfalse;
		}
		ent->clipmask |= CONTENTS_BODY;
	}
	else
	{//FIXME: Presumption
		if ( ent->s.eFlags & EF_NODRAW )
		{//We're invisible too, so set contents to none
			ent->r.contents = 0;
		}
		else
		{
			ent->r.contents = CONTENTS_CORPSE;
		}
		if (ent->NPC) ent->clipmask &= ~CONTENTS_BODY;
	}
	trap_LinkEntity(ent);
	return qtrue;
}

/*
============
Q3_SetForwardMove

?
============
*/
static void Q3_SetForwardMove(int entID, int fmoveVal)
{
	if (g_entities[entID].client)
		g_entities[entID].client->forced_forwardmove = (fmoveVal < -127 ? -127 : fmoveVal > 127 ? 127 : fmoveVal);
}

/*
============
Q3_SetRightMove

?
============
*/
static void Q3_SetRightMove(int entID, int rmoveVal)
{
	if (g_entities[entID].client)
		g_entities[entID].client->forced_rightmove = (rmoveVal < -127 ? -127 : rmoveVal > 127 ? 127 : rmoveVal);
}

/*
============
Q3_SetLockAngle

?
============
*/
static void Q3_SetLockAngle(int entID, const char *lockAngle)
{
	gentity_t *ent = &g_entities[entID];
	scriptActorState_t *state = &scriptActors[entID];
	if (!ent->client) return;
	state->changed |= ACTOR_LOCKYAW;
	state->lockedYaw = Q_stricmp(lockAngle, "off") != 0;
	state->lockYaw = !Q_stricmp(lockAngle, "auto") ? ent->client->ps.viewangles[YAW] : atof(lockAngle);
	if (!(state->lockYaw >= -360000 && state->lockYaw <= 360000)) state->lockYaw = 0;
	state->lockYaw = AngleNormalize360(state->lockYaw);
	if (ent->NPC && state->lockedYaw) ent->NPC->lockedDesiredYaw = ent->NPC->desiredYaw = state->lockYaw;
}
qboolean Q3_ScriptLockedYaw(const gentity_t *ent, float *yaw)
{
	if (!ent || ent->s.number < 0 || ent->s.number >= MAX_GENTITIES || !scriptActors[ent->s.number].lockedYaw) return qfalse;
	*yaw = scriptActors[ent->s.number].lockYaw;
	return qtrue;
}


/*
============
Q3_CameraGroup

?
============
*/
static void Q3_CameraGroup( int entID, char *camG)
{
	//[CoOp]
	gentity_t *ent = &g_entities[entID];

	if(!ent || !ent->inuse)
	{
		G_DebugPrint( WL_WARNING, "Q3_CameraGroup: Invalid Ent\n");
		return;
	}

	ent->cameraGroup = G_NewString(camG);

	/*
	G_DebugPrint( WL_WARNING, "Q3_CameraGroup: NOT SUPPORTED IN MP\n");
	return;
	*/
	//[/CoOp]
}

/*
============
Q3_CameraGroupZOfs

?
============
*/
static void Q3_CameraGroupZOfs(float offset)
{
	GCam_SetGroupZOffset(offset);
	GCam_Send(-1, "zoffset %f", offset);
}
/*
============
Q3_CameraGroup

?
============
*/
static void Q3_CameraGroupTag(char *tag)
{
	const char *scan;
	if (!tag || !Q_stricmp(tag, "none") || !Q_stricmp(tag, "null")) tag = "";
	for (scan = tag; *scan; ++scan) if (*scan <= ' ' || *scan == '"' || *scan == ';' || *scan == '\\') return;
	GCam_SetGroupTag(tag);
	GCam_Send(-1, "tag \"%s\"", tag);
}

/*
============
Q3_RemoveRHandModel
============
*/
static void Q3_RemoveRHandModel(int entID, char *unused) { ScriptHandModel(entID, 0, "");
}

/*
============
Q3_AddRHandModel
============
*/
static void Q3_AddRHandModel(int entID, char *model) { ScriptHandModel(entID, 0, model);
}

/*
============
Q3_AddLHandModel
============
*/
static void Q3_AddLHandModel(int entID, char *model) { ScriptHandModel(entID, 1, model);
}

/*
============
Q3_RemoveLHandModel
============
*/
static void Q3_RemoveLHandModel(int entID, char *unused) { ScriptHandModel(entID, 1, "");
}

/*
============
Q3_LookTarget

?
============
*/
//[CoOp]
extern void NPC_SetLookTarget( gentity_t *self, int entNum, int clearTime );
extern void NPC_ClearLookTarget( gentity_t *self );
//[/CoOp]
static void Q3_LookTarget( int entID, char *targetName)
{
	//[CoOp]
	vec3_t viewspot;
	gentity_t	*ent  = &g_entities[entID];
	gentity_t	*targ;

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_LookTarget: invalid entID %d\n", entID);
		return;
	}

	if ( !ent->client )
	{
		G_DebugPrint( WL_ERROR, "Q3_LookTarget: '%s' is not an NPC/player!\n", ent->targetname );
		return;
	}

	if(Q_stricmp("none", targetName) == 0 || Q_stricmp("NULL", targetName) == 0)
	{//clearing look target
		NPC_ClearLookTarget( ent );
		return;
	}

	targ = G_Find(NULL, FOFS(targetname), targetName);
	if(!targ)
	{
		targ  = G_Find(NULL, FOFS(script_targetname), targetName);
		if (!targ)
		{
			targ  = G_Find(NULL, FOFS(NPC_targetname), targetName);
			if (!targ)
			{
				if(!strcmp(targetName, "player"))
				{//players probably haven't spawned in yet.  just use the spawnpoin
					targ = SelectSPSpawnPoint(viewspot, viewspot);
				}

				if(!targ)
				{
					G_DebugPrint( WL_ERROR, "Q3_LookTarget: Can't find ent %s\n", targetName );
					return;
				}
			}
		}
	}

	NPC_SetLookTarget( ent, targ->s.number, 0 );
	//G_DebugPrint( WL_WARNING, "Q3_LookTarget: NOT SUPPORTED IN MP\n");
	//return;
	//[/CoOp]
}

/*
============
Q3_Face

?
============
*/
static void Q3_Face(int entID, int expression, float holdtime)
{
	int duration;
	scriptActorState_t *state = &scriptActors[entID];
	if (!(holdtime >= 0)) holdtime = 0;
	if (holdtime > 1200) holdtime = 1200;
	duration = (int)(holdtime * 1000);
	// Eyes remain independently forced until their opposite command, even when
	// an authored expression changes or finishes in the meantime.
	if (expression == SET_FACEEYESCLOSED || expression == SET_FACEEYESOPENED)
	{
		state->changed |= ACTOR_EYES;
		state->eyes = expression;
		duration = -1;
	}
	else
	{
		state->changed |= ACTOR_FACE;
		state->face = expression;
		state->faceUntil = level.time + duration;
	}
	ScriptActorSend(-1, &g_entities[entID], va("face %s %d", GetStringForID(setTable, expression), duration));
}

/*
============
Q3_SetLocation
  Description	: 
  Return type	: qboolean 
  Argument		:  int entID
  Argument		: const char *location
============
*/
static qboolean Q3_SetLocation(int entID, const char *location)
{
	gentity_t *ent = &g_entities[entID];
	if (!location || !*location || !Q_stricmp(location, "none") || !Q_stricmp(location, "null"))
	{
		trap_ICARUS_TaskIDComplete(ent, TID_LOCATION);
		return qtrue;
	}
	if (Q3_AtNamedLocation(ent, location)) return qtrue;
	ent->message = G_NewString(location);
	return qfalse;
}

/*
============
Q3_SetPlayerLocked
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: qboolean locked
============
*/
//[CoOp]
//moved up
//qboolean	player_locked = qfalse;
//[/CoOp]
static void Q3_SetPlayerLocked(int entID, qboolean locked)
{
	int i;
	player_locked = locked;
	for (i = 0; i < level.maxclients; ++i)
	{
		gentity_t *player = &g_entities[i];
		if (!player->inuse || !player->client || (player->r.svFlags & SVF_BOT) ||
			player->client->pers.connected != CON_CONNECTED || player->client->sess.sessionTeam == TEAM_SPECTATOR) continue;
		VectorClear(player->client->ps.velocity);
	}
}

/*
============
Q3_SetLockPlayerWeapons
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: qboolean locked
============
*/
static void Q3_SetLockPlayerWeapons(int entID, qboolean locked)
{
	int i;
	for (i = 0; i < level.maxclients; ++i)
	{
		gentity_t *player = &g_entities[i];
		if (!player->inuse || !player->client || (player->r.svFlags & SVF_BOT)) continue;
		// Preserve OBP campaign profile equipment. JK2 scripts such as
		// ns_streets/force-weapons_ns1 lock weapons until a later scripted
		// encounter, even though their forced WP_NONE is intentionally
		// ignored in OBP. Cinematic player_locked/in_camera still applies.
		if (Q3_PreserveProfileLoadoutForSPPlayer(player)) {
			player->client->scriptWeaponsLocked = qfalse;
			continue;
		}
		player->client->scriptWeaponsLocked = locked;
	}
}


/*
============
Q3_SetNoImpactDamage
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: qboolean locked
============
*/
static void Q3_SetNoImpactDamage( int entID, qboolean noImp )
{
	//[CoOp]
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetNoImpactDamage: invalid entID %d\n", entID);
		return;
	}
	ent->flags &= ~FL_NO_IMPACT_DMG;

	if( noImp )
	{
		ent->flags |= FL_NO_IMPACT_DMG;
	}
	//G_DebugPrint( WL_WARNING, "Q3_SetNoImpactDamage: NOT SUPPORTED IN MP\n");
	//[/CoOp]
}

/*
============
Q3_SetBehaviorSet

?
============
*/
static qboolean Q3_SetBehaviorSet( int entID, int toSet, const char *scriptname)
{
	gentity_t	*ent  = &g_entities[entID];
	bSet_t		bSet = BSET_INVALID;

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetBehaviorSet: invalid entID %d\n", entID);
		return qfalse;
	}

	switch(toSet)
	{
	case SET_SPAWNSCRIPT:
		bSet = BSET_SPAWN;
		break;
	case SET_USESCRIPT:
		bSet = BSET_USE;
		break;
	case SET_AWAKESCRIPT:
		bSet = BSET_AWAKE;
		break;
	case SET_ANGERSCRIPT:
		bSet = BSET_ANGER;
		break;
	case SET_ATTACKSCRIPT:
		bSet = BSET_ATTACK;
		break;
	case SET_VICTORYSCRIPT:
		bSet = BSET_VICTORY;
		break;
	case SET_LOSTENEMYSCRIPT:
		bSet = BSET_LOSTENEMY;
		break;
	case SET_PAINSCRIPT:
		bSet = BSET_PAIN;
		break;
	case SET_FLEESCRIPT:
		bSet = BSET_FLEE;
		break;
	case SET_DEATHSCRIPT:
		bSet = BSET_DEATH;
		break;
	case SET_DELAYEDSCRIPT:
		bSet = BSET_DELAYED;
		break;
	case SET_BLOCKEDSCRIPT:
		bSet = BSET_BLOCKED;
		break;
	case SET_FFIRESCRIPT:
		bSet = BSET_FFIRE;
		break;
	case SET_FFDEATHSCRIPT:
		bSet = BSET_FFDEATH;
		break;
	case SET_MINDTRICKSCRIPT:
		bSet = BSET_MINDTRICK;
		break;
	}

	if(bSet < BSET_SPAWN || bSet >= NUM_BSETS)
	{
		return qfalse;
	}

	if(!Q_stricmp("NULL", scriptname))
	{
		if ( ent->behaviorSet[bSet] != NULL )
		{
//			gi.TagFree( ent->behaviorSet[bSet] );
		}

		ent->behaviorSet[bSet] = NULL;
		//memset( &ent->behaviorSet[bSet], 0, sizeof(ent->behaviorSet[bSet]) );
	}
	else
	{
		if ( scriptname )
		{
			if ( ent->behaviorSet[bSet] != NULL )
			{
//				gi.TagFree( ent->behaviorSet[bSet] );
			}
			
			ent->behaviorSet[bSet] = G_NewString( (char *) scriptname );	//FIXME: This really isn't good...
		}

		//ent->behaviorSet[bSet] = scriptname;
		//strncpy( (char *) &ent->behaviorSet[bSet], scriptname, MAX_BSET_LENGTH );
	}
	return qtrue;
}

/*
============
Q3_SetDelayScriptTime

?
============
*/
static void Q3_SetDelayScriptTime(int entID, int delayTime)
{
	g_entities[entID].delayScriptTime = level.time + (delayTime > 0 ? delayTime : 1);
}

	


/*
============
Q3_SetPlayerUsable
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: qboolean usable
============
*/
static void Q3_SetPlayerUsable( int entID, qboolean usable )
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetPlayerUsable: invalid entID %d\n", entID);
		return;
	}

	if(usable)
	{
		ent->r.svFlags |= SVF_PLAYER_USABLE;
	}
	else
	{
		ent->r.svFlags &= ~SVF_PLAYER_USABLE;
	}
}

/*
============
Q3_SetDisableShaderAnims
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: int disabled
============
*/
static void Q3_SetDisableShaderAnims( int entID, int disabled )
{
	//[CoOp]
	gentity_t *ent = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetDisableShaderAnims: invalid entID %d\n", entID);
		return;
	}

	if ( disabled )
	{
		ent->s.eFlags |= EF_DISABLE_SHADER_ANIM;
	}
	else
	{
		ent->s.eFlags &= ~EF_DISABLE_SHADER_ANIM;
	}
	//G_DebugPrint( WL_WARNING, "Q3_SetDisableShaderAnims: NOT SUPPORTED IN MP\n");
	//[/CoOp]
}

/*
============
Q3_SetShaderAnim
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: int disabled
============
*/
static void Q3_SetShaderAnim( int entID, int disabled )
{
	//[CoOp]
	gentity_t *ent = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetShaderAnim: invalid entID %d\n", entID);
		return;
	}

	if ( disabled )
	{
		ent->s.eFlags |= EF_SHADER_ANIM;
	}
	else
	{
		ent->s.eFlags &= ~EF_SHADER_ANIM;
	}
	//G_DebugPrint( WL_WARNING, "Q3_SetShaderAnim: NOT SUPPORTED IN MP\n");
	//[/CoOp]
}

/*
============
Q3_SetStartFrame
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: int startFrame
============
*/
static void Q3_SetStartFrame( int entID, int startFrame )
{
	//[CoOp]
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetStartFrame: invalid entID %d\n", entID);
		return;
	}

	if ( ent->client )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetLoopAnim: command not valid on players/NPCs!\n" );
		return;
	}

	if ( startFrame >= 0 )
	{
		ent->s.frame = startFrame;
		ent->startFrame = startFrame;
	}
	//G_DebugPrint( WL_WARNING, "Q3_SetStartFrame: NOT SUPPORTED IN MP\n");
	//[/CoOp]
}


/*
============
Q3_SetEndFrame
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: int endFrame
============
*/
static void Q3_SetEndFrame( int entID, int endFrame )
{
	//[CoOp]
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetEndFrame: invalid entID %d\n", entID);
		return;
	}

	if ( ent->client )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetEndFrame: command not valid on players/NPCs!\n" );
		return;
	}

	if ( endFrame >= 0 )
	{
		ent->endFrame = endFrame;
	}
	//G_DebugPrint( WL_WARNING, "Q3_SetEndFrame: NOT SUPPORTED IN MP\n");
	//[/CoOp]
}

/*
============
Q3_SetAnimFrame
  Description	: 
  Return type	: static void 
  Argument		:  int entID
  Argument		: int startFrame
============
*/
static void Q3_SetAnimFrame( int entID, int animFrame )
{
	//[CoOp]
		gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetAnimFrame: invalid entID %d\n", entID);
		return;
	}

	if ( ent->client )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetAnimFrame: command not valid on players/NPCs!\n" );
		return;
	}

	if ( animFrame >= ent->endFrame )
	{
		ent->s.frame = ent->endFrame;
	}
	else if ( animFrame >= ent->startFrame )
	{
		ent->s.frame = animFrame;
	}
	else
	{
		// FIXME/NOTE: Set s.frame anyway??
		G_DebugPrint( WL_WARNING, "Q3_SetAnimFrame: value must be valid number between StartFrame and EndFrame.\n" );
		return;
	}
	//G_DebugPrint( WL_WARNING, "Q3_SetAnimFrame: NOT SUPPORTED IN MP\n");
	//[/CoOp]
}

/*
============
Q3_SetLoopAnim
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: qboolean loopAnim
============
*/
static void Q3_SetLoopAnim(int entID, qboolean loopAnim)
{
	if (!g_entities[entID].client) g_entities[entID].loopAnim = loopAnim;
}


/*
============
Q3_SetShields
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: qboolean shields
============
*/
static void Q3_SetShields(int entID, qboolean shields)
{
	gNPC_t *npc = g_entities[entID].NPC;
	if (!npc) return;
	if (shields) npc->aiFlags |= NPCAI_SHIELDS;
	else npc->aiFlags &= ~NPCAI_SHIELDS;
}

/*
============
Q3_SetSaberActive
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: qboolean shields
============
*/
//[SPPortComplete]
static void Q3_SetSaberActive( int entID, qboolean active )
{
	gentity_t *ent = &g_entities[entID];

	if (!ent || !ent->inuse)
	{
		//[CoOp]
		G_DebugPrint( WL_WARNING, "Q3_SetSaberActive: invalid entID %d\n", entID);
		//[/CoOp]
		return;
	}

	if (!ent->client)
	{
		G_DebugPrint( WL_WARNING, "Q3_SetSaberActive: %d is not a client\n", entID);
	}

	G_CampaignPlayerWeapon(ent, qfalse);
    if (!G_CampaignPlayerSaberAllowed(ent)) {
        G_CampaignRestrictPlayerSaber(ent);
        return;
    }

	//[CoOp] SP Code
	//try to switch to the saber if we're not using it.
	if (ent->client && ent->client->ps.weapon != WP_SABER )
	{
		if ( (ent->client->ps.stats[STAT_WEAPONS]&(1<<WP_SABER)) )
		{//change to it right now
			if ( ent->NPC )
			{
				ChangeWeapon( ent, WP_SABER );
			}
			else
			{
				gitem_t *item = BG_FindItemForWeapon( WP_SABER );
				RegisterItem( item );	//make sure the weapon is cached in case this runs at startup
				G_AddEvent( ent, EV_ITEM_PICKUP, (item - bg_itemlist) );
				//CG_ChangeWeapon( WP_SABER );
			}
			ent->client->ps.weapon = WP_SABER;
			ent->client->ps.weaponstate = WEAPON_READY;
			G_AddEvent( ent, EV_GENERAL_SOUND, G_SoundIndex( "sound/weapons/change.wav" ));
		}
		else
		{
			G_DebugPrint( WL_ERROR, "Q3_SetSaberActive: '%s' is not using a saber!\n", ent->targetname );
			return;
		}
	}
	//[/CoOp]
	
	//ok, toggle the saber then.
	//fixme: Take into account player being in state where saber won't toggle? For now we simply won't care.
	
	//[CoOp]
	//was reversed
	if (ent->client && !active && (!ent->client->ps.saberHolstered ||
		(CampaignWeaponPlayer(ent) && !BG_SabersOff(&ent->client->ps))))
	//if (!ent->client->ps.saberHolstered && active)
	//[/CoOp]
	{
		Cmd_ToggleSaber_f(ent);
	}
	//[CoOp]
	//was reversed
	else if (ent->client && BG_SabersOff( &ent->client->ps ) && active)
	//else if (BG_SabersOff( &ent->client->ps ) && !active)
	//[/CoOp]
	{
		Cmd_ToggleSaber_f(ent);
	}
}
//[/SPPortComplete]

/*
============
Q3_SetNoKnockback
  Description	: 
  Return type	: void 
  Argument		:  int entID
  Argument		: qboolean noKnockback
============
*/
static void Q3_SetNoKnockback( int entID, qboolean noKnockback )
{
	gentity_t	*ent  = &g_entities[entID];

	if ( !ent )
	{
		G_DebugPrint( WL_WARNING, "Q3_SetNoKnockback: invalid entID %d\n", entID);
		return;
	}

	if ( noKnockback )
	{
		ent->flags |= FL_NO_KNOCKBACK;
	}
	else
	{
		ent->flags &= ~FL_NO_KNOCKBACK;
	}
}

/*
============
Q3_SetCleanDamagingEnts
  Description	: 
  Return type	: void 
============
*/
static void Q3_SetCleanDamagingEnts(void)
{
	int i;
	for (i = MAX_CLIENTS; i < level.num_entities; ++i)
	{
		gentity_t *ent = &g_entities[i];
		if (!ent->inuse) continue;
		if (!ent->client && (ent->s.weapon == WP_DET_PACK || ent->s.weapon == WP_TRIP_MINE || ent->s.weapon == WP_THERMAL)) G_FreeEntity(ent);
		else if (ent->client && ent->NPC && ent->client->NPC_class == CLASS_SEEKER && ent->health > 0)
			G_Damage(ent, ent, ent, NULL, NULL, 999, 0, MOD_UNKNOWN);
	}
}

vec4_t textcolor_caption;
vec4_t textcolor_center;
vec4_t textcolor_scroll;

/*
-------------------------
SetTextColor
-------------------------
*/
static void SetTextColor(vec4_t color, const char *name)
{
	int i;
	static const char *names[] = { "black", "red", "green", "yellow", "blue", "cyan", "magenta", "white" };
	for (i = 0; i < 8; ++i) if (!Q_stricmp(name, names[i])) { VectorCopy4(g_color_table[i], color); return; }
	if (sscanf(name, "%f %f %f %f", &color[0], &color[1], &color[2], &color[3]) < 3) VectorCopy4(colorWhite, color);
}

/*
=============
Q3_SetCaptionTextColor

Change color text prints in
=============
*/
static void Q3_SetCaptionTextColor(const char *name)
{
	SetTextColor(textcolor_caption, name);
	trap_SendServerCommand(-1, va("spTextColor caption %f %f %f %f", textcolor_caption[0], textcolor_caption[1], textcolor_caption[2], textcolor_caption[3]));
}

/*
=============
Q3_SetCenterTextColor

Change color text prints in
=============
*/
static void Q3_SetCenterTextColor(const char *name)
{
	SetTextColor(textcolor_center, name);
	trap_SendServerCommand(-1, va("spTextColor center %f %f %f %f", textcolor_center[0], textcolor_center[1], textcolor_center[2], textcolor_center[3]));
}

/*
=============
Q3_SetScrollTextColor

Change color text prints in
=============
*/
static void Q3_SetScrollTextColor(const char *name)
{
	SetTextColor(textcolor_scroll, name);
	trap_SendServerCommand(-1, va("spTextColor scroll %f %f %f %f", textcolor_scroll[0], textcolor_scroll[1], textcolor_scroll[2], textcolor_scroll[3]));
}

/*
=============
Q3_ScrollText

Prints a message in the center of the screen
=============
*/
static void Q3_ScrollText(const char *text)
{
	ScriptText("scroll", text, 10000);
}

/*
=============
Q3_LCARSText

Prints a message in the center of the screen giving it an LCARS frame around it
=============
*/
static void Q3_LCARSText(const char *text)
{
	ScriptText("caption", text, 5000);
}

void UnLockDoors(gentity_t *const ent);
void LockDoors(gentity_t *const ent);

//[CoOp]
void UpdatePlayerCameraOrigin(gentity_t * ent, vec3_t newPos);
//[/CoOp]

extern void Jedi_Cloak(gentity_t *ent);
extern void Jedi_Decloak(gentity_t *ent);
extern qboolean G_SetSaber(gentity_t *ent, int number, char *name, qboolean override);
extern void SetupGameGhoul2Model(gentity_t *ent, char *model, char *skin);
extern saber_colors_t TranslateSaberColor(const char *name);
extern void G_Dismember(gentity_t *, gentity_t *, vec3_t, int, float, float, int, qboolean);

static qboolean Q3_SetCampaignField(gentity_t *ent, int field, const char *data)
{
	int id = ent->s.number, number, blade;
	qboolean active = !Q_stricmp(data, "true") || !strcmp(data, "1");
	scriptActorState_t *state = &scriptActors[id];
	switch (field)
	{
	case SET_OBJECTIVE_SUCCEEDED_NO_UPDATE: G_CampaignObjective(data, 5); break;
	case SET_CENTERTEXT: ScriptText("center", data, 5000); break;
	case SET_RAILCENTERTRACKLOCKED: Rail_LockCenterOfTrack(data); break;
	case SET_RAILCENTERTRACKUNLOCKED: Rail_UnLockCenterOfTrack(data); break;
	case SET_SECURITY_KEY: G_CampaignGiveKey(ent, data); break;
	case SET_DAMAGEENTITY: G_Damage(ent, ent, ent, NULL, NULL, atoi(data), 0, MOD_UNKNOWN); break;
	case SET_BOBA_JET_PACK:
		if (ent->NPC && ent->client && (ent->client->NPC_class == CLASS_BOBAFETT || ent->client->NPC_class == CLASS_ROCKETTROOPER))
		{ if (active) Boba_FlyStart(ent); else Boba_FlyStop(ent); }
		break;
	case SET_CLOAK:
		if (ent->client) { if (active) Jedi_Cloak(ent); else Jedi_Decloak(ent); }
		break;
	case SET_NO_ANGLES:
		state->changed |= ACTOR_NOANGLES; state->noAngles = active;
		ScriptActorSend(-1, ent, va("noangles %d", active));
		break;
	case SET_FIRE_WEAPON_NO_ANIM:
		if (ent->NPC) { if (active) ent->NPC->scriptFlags |= SCF_FIRE_WEAPON_NO_ANIM; else ent->NPC->scriptFlags &= ~SCF_FIRE_WEAPON_NO_ANIM; }
		break;
	case SET_SABER1: case SET_SABER2:
		if (G_CampaignPlayerWeapon(ent, qfalse)) break;
		if (!G_CampaignPlayerSaberAllowed(ent)) { G_CampaignRestrictPlayerSaber(ent); break; }
		if (ent->client && !Q3_PreserveProfileLoadoutForSPPlayer(ent))
		{
			number = field == SET_SABER2;
			G_SetSaber(ent, number, (char *)data, qtrue);
			if (ent->NPC) { if (number) ent->s.npcSaber2 = !Q_stricmp(data, "none") ? 0 : G_ModelIndex(va("@%s", data)); else ent->s.npcSaber1 = G_ModelIndex(va("@%s", data)); }
		}
		break;
	case SET_SABER1BLADEON: case SET_SABER1BLADEOFF: case SET_SABER2BLADEON: case SET_SABER2BLADEOFF:
		if (!ent->client) break;
		if (!G_CampaignPlayerSaberAllowed(ent)) { G_CampaignRestrictPlayerSaber(ent); break; }
		number = field == SET_SABER2BLADEON || field == SET_SABER2BLADEOFF;
		blade = atoi(data); active = field == SET_SABER1BLADEON || field == SET_SABER2BLADEON;
		if (blade < 0 || blade >= ent->client->saber[number].numBlades || blade >= MAX_BLADES) break;
		state->changed |= ACTOR_BLADES;
		if (active) { state->bladeOff[number] &= ~(1u << blade); ent->client->ps.saberHolstered = 0; }
		else state->bladeOff[number] |= 1u << blade;
		ent->client->saber[number].blade[blade].active = active;
		ScriptActorSend(-1, ent, va("blade %d %d %d", number, blade, active));
		break;
	case SET_SABER1_COLOR1: case SET_SABER1_COLOR2: case SET_SABER2_COLOR1: case SET_SABER2_COLOR2:
		if (G_CampaignPlayerWeapon(ent, qfalse)) break;
		if (!ent->client || Q3_PreserveProfileLoadoutForSPPlayer(ent)) break;
		number = field == SET_SABER2_COLOR1 || field == SET_SABER2_COLOR2;
		blade = field == SET_SABER1_COLOR2 || field == SET_SABER2_COLOR2;
		state->changed |= ACTOR_COLORS;
		state->colorMask |= 1u << (number * MAX_BLADES + blade);
		state->bladeColor[number][blade] = TranslateSaberColor(data);
		ent->client->saber[number].blade[blade].color = state->bladeColor[number][blade];
		ScriptActorSend(-1, ent, va("color %d %d %d", number, blade, state->bladeColor[number][blade]));
		break;
	case SET_PLAYERMODEL:
		if (ent->NPC && ent->client && ScriptResourceName(data)) SetupGameGhoul2Model(ent, (char *)data, NULL);
		break;
	case SET_SKIN:
		if (ent->NPC && ScriptResourceName(data))
		{
			state->changed |= ACTOR_SKIN; Q_strncpyz(state->skin, data, sizeof(state->skin));
			ScriptActorSend(-1, ent, va("skin \"%s\"", data));
		}
		break;
	case SET_VEHICLE: Q3_Use(id, data); break;
	case SET_SABER_ORIGIN:
		if (ent->client && ent->client->ps.saberEntityNum > 0 && ent->client->ps.saberEntityNum < ENTITYNUM_WORLD)
		{
			vec3_t origin;
			if (sscanf(data, "%f %f %f", &origin[0], &origin[1], &origin[2]) == 3)
			{
				gentity_t *saber = &g_entities[ent->client->ps.saberEntityNum];
				if (saber->inuse) { G_SetOrigin(saber, origin); trap_LinkEntity(saber); }
			}
		}
		break;
	case SET_DISMEMBER_LIMB:
		if (ent->client && ent->ghoul2)
		{
			int limb = !Q_stricmp(data, "HL_HEAD") ? G2_MODELPART_HEAD : !Q_stricmp(data, "HL_WAIST") ? G2_MODELPART_WAIST :
				!Q_stricmp(data, "HL_ARM_LT") ? G2_MODELPART_LARM : !Q_stricmp(data, "HL_ARM_RT") ? G2_MODELPART_RARM :
				!Q_stricmp(data, "HL_HAND_RT") ? G2_MODELPART_RHAND : !Q_stricmp(data, "HL_LEG_LT") ? G2_MODELPART_LLEG :
				!Q_stricmp(data, "HL_LEG_RT") ? G2_MODELPART_RLEG : -1;
			if (limb >= 0) G_Dismember(ent, ent, ent->r.currentOrigin, limb, 90, 0, ent->client->ps.torsoAnim, qtrue);
		}
		break;
	case SET_FORCE_HEAL: Q3_SetForcePower(id, FP_HEAL, active); break;
	case SET_FORCE_SPEED: Q3_SetForcePower(id, FP_SPEED, active); break;
	case SET_FORCE_PUSH: Q3_SetForcePower(id, FP_PUSH, active); break;
	case SET_FORCE_PUSH_FAKE:
		if (ent->client) NPC_SetAnim(ent, SETANIM_TORSO, BOTH_FORCEPUSH, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
		break;
	case SET_FORCE_MIND_TRICK: Q3_SetForcePower(id, FP_TELEPATHY, active); break;
	case SET_FORCE_GRIP: Q3_SetForcePower(id, FP_GRIP, active); break;
	case SET_FORCE_LIGHTNING: Q3_SetForcePower(id, FP_LIGHTNING, active); break;
	case SET_FORCE_RAGE: Q3_SetForcePower(id, FP_RAGE, active); break;
	case SET_FORCE_ABSORB: Q3_SetForcePower(id, FP_ABSORB, active); break;
	case SET_FORCE_DRAIN: Q3_SetForcePower(id, FP_DRAIN, active); break;
	case SET_FORCE_SABERTHROW:
		Q3_SetForcePower(id, FP_SABERTHROW, active); break;
	case SET_FACESMILE: case SET_FACEGLAD: case SET_FACEHAPPY: case SET_FACESHOCKED: Q3_Face(id, field, atof(data)); break;
	case SET_COLLIDABLE_ROFFS:
		// Raven retained this authored flag but no longer consumed it. Keep its
		// value for compatible scripts without inventing collision behavior.
		g_bCollidableRoffs = active; break;
	default: return qfalse;
	}
	return qtrue;
}
//returns qtrue if it got to the end, otherwise qfalse.
static void Q3_PlayCampaignVideo(const char *name)
{
	if (!g_allowROQ.integer)
	{
		G_DebugPrint(WL_VERBOSE, "Scripted video '%s' disabled by g_allowROQ 0\n", name);
		return;
	}
	G_CampaignVideo(name);
}

qboolean Q3_Set( int taskID, int entID, const char *type_name, const char *data )
{
	gentity_t	*ent;
	float		float_data;
	int			int_data, toSet;
	vec3_t		vector_data;

	//[CoOp]
	vec3_t		vector2_data;
	vec4_t		color, color2;
	float		float2_data;
	//slightly smaller than the largest possible message size to account for data getting wrapped around it 
	//before being used.
	char		char_data[1000]; 
	//[/CoOp]

	if (!type_name || !data) return qtrue;
	Q_strncpyz(char_data, data, sizeof(char_data));
	if (!Q_stricmp(type_name, "__obp_camera"))
	{
		G_CampaignCameraCommand(data);
		return qtrue;
	}
	if (entID < 0 || entID >= MAX_GENTITIES) return qtrue;
	ent = &g_entities[entID];
	//Set this for callbacks
	toSet = GetIDForString( setTable, type_name );
	if (Q3_SetCampaignField(ent, toSet, data)) return qtrue;

	//TODO: Throw in a showscript command that will list each command and what they're doing...
	//		maybe as simple as printing that line of the script to the console preceeded by the person's name?
	//		showscript can take any number of targetnames or "all"?  Groupname?
	switch ( toSet )
	{
	//[SPPortComplete]
	case SET_ORIGIN:
		if (sscanf(data, "%f %f %f", &vector_data[0], &vector_data[1], &vector_data[2]) != 3) {
			G_DebugPrint(WL_WARNING, "Q3_GetVector: Failed to read 3 float values for origin\n");
			return qtrue;  // Or handle the error appropriately
		}
		Q3_SetScriptedOrigin(ent, vector_data);
		if (ent->classname && Q_strncmp("NPC_", ent->classname, 4) == 0) { // hack for moving spawners
			VectorCopy(vector_data, ent->s.origin);
		}

		//[CoOp]
		// Q3_SetScriptedOrigin also updates the camera's saved return position.
		// SP Code
		if (ent->client) { // clear jump start positions so we don't take damage when we land...
			// COOPFIXME RAFIXME - Implement jumpZStart?
			ent->client->ps.fd.forceJumpZStart = vector_data[2];
			// ent->client->ps.jumpZStart = ent->client->ps.forceJumpZStart = vector_data[2];
		}
		trap_LinkEntity(ent);
		//[/CoOp]
		break;

	//[/SPPortComplete]

	case SET_TELEPORT_DEST:
		if (sscanf(data, "%f %f %f", &vector_data[0], &vector_data[1], &vector_data[2]) != 3) {
			G_DebugPrint(WL_WARNING, "Q3_GetVector: Failed to read 3 float values for teleport destination\n");
			return qtrue;
		}
		if (!Q3_SetTeleportDest(entID, vector_data))
		{
			trap_ICARUS_TaskIDSet(ent, TID_MOVE_NAV, taskID);
			return qfalse;
		}
		break;

	case SET_COPY_ORIGIN:
		Q3_SetCopyOrigin( entID, (char *) data );
		break;

	case SET_ANGLES:
		if (sscanf(data, "%f %f %f", &vector_data[0], &vector_data[1], &vector_data[2]) != 3) {
			G_DebugPrint(WL_WARNING, "Q3_GetVector: Failed to read 3 float values for angles\n");
			return qtrue; // or handle the error in another way
		}
		Q3_SetAngles(entID, vector_data);
		break;

	case SET_XVELOCITY:
		float_data = atof((char *) data);
		Q3_SetVelocity( entID, 0, float_data);
		break;
	
	case SET_YVELOCITY:
		float_data = atof((char *) data);
		Q3_SetVelocity( entID, 1, float_data);
		break;

	case SET_ZVELOCITY:
		float_data = atof((char *) data);
		Q3_SetVelocity( entID, 2, float_data);
		break;

	case SET_Z_OFFSET:
		float_data = atof((char *) data);
		Q3_SetOriginOffset( entID, 2, float_data);
		break;

	case SET_ENEMY:
		Q3_SetEnemy( entID, (char *) data );
		break;

	case SET_LEADER:
		Q3_SetLeader( entID, (char *) data );
		break;

	case SET_NAVGOAL:
		if ( Q3_SetNavGoal( entID, (char *) data ) )
		{
			trap_ICARUS_TaskIDSet( ent, TID_MOVE_NAV, taskID );
			return qfalse;	//Don't call it back
		}
		break;

	case SET_ANIM_UPPER:
		if ( Q3_SetAnimUpper( entID, (char *) data ) )
		{
			Q3_TaskIDClear( &ent->taskID[TID_ANIM_BOTH] );//We only want to wait for the top
			trap_ICARUS_TaskIDSet( ent, TID_ANIM_UPPER, taskID );
			return qfalse;	//Don't call it back
		}
		break;

	case SET_ANIM_LOWER:
		if ( Q3_SetAnimLower( entID, (char *) data ) )
		{
			Q3_TaskIDClear( &ent->taskID[TID_ANIM_BOTH] );//We only want to wait for the bottom
			trap_ICARUS_TaskIDSet( ent, TID_ANIM_LOWER, taskID );
			return qfalse;	//Don't call it back
		}
		break;

	case SET_ANIM_BOTH:
		{
			int	both = 0;
			if ( Q3_SetAnimUpper( entID, (char *) data ) )
			{
				trap_ICARUS_TaskIDSet( ent, TID_ANIM_UPPER, taskID );
				both++;
			}
			if ( Q3_SetAnimLower( entID, (char *) data ) )
			{
				trap_ICARUS_TaskIDSet( ent, TID_ANIM_LOWER, taskID );
				both++;
			}
			if ( both >= 2 )
			{
				trap_ICARUS_TaskIDSet( ent, TID_ANIM_BOTH, taskID );
			}
			if ( both )
			{
				return qfalse;	//Don't call it back
			}
		}
		break;
	
	case SET_ANIM_HOLDTIME_LOWER:
		int_data = atoi((char *) data);
		Q3_SetAnimHoldTime( entID, int_data, qtrue );
		if (!ent->client || int_data <= 0) return qtrue;
		Q3_TaskIDClear( &ent->taskID[TID_ANIM_BOTH] );//We only want to wait for the bottom
		trap_ICARUS_TaskIDSet( ent, TID_ANIM_LOWER, taskID );
		return qfalse;	//Don't call it back
		break;

	case SET_ANIM_HOLDTIME_UPPER:
		int_data = atoi((char *) data);
		Q3_SetAnimHoldTime( entID, int_data, qfalse );
		if (!ent->client || int_data <= 0) return qtrue;
		Q3_TaskIDClear( &ent->taskID[TID_ANIM_BOTH] );//We only want to wait for the top
		trap_ICARUS_TaskIDSet( ent, TID_ANIM_UPPER, taskID );
		return qfalse;	//Don't call it back
		break;

	case SET_ANIM_HOLDTIME_BOTH:
		int_data = atoi((char *) data);
		Q3_SetAnimHoldTime( entID, int_data, qfalse );
		Q3_SetAnimHoldTime( entID, int_data, qtrue );
		if (!ent->client || int_data <= 0) return qtrue;
		trap_ICARUS_TaskIDSet( ent, TID_ANIM_BOTH, taskID );
		trap_ICARUS_TaskIDSet( ent, TID_ANIM_UPPER, taskID );
		trap_ICARUS_TaskIDSet( ent, TID_ANIM_LOWER, taskID );
		return qfalse;	//Don't call it back
		break;

	case SET_PLAYER_TEAM:
//[CoOp]
//[SuperDindon]
		//G_DebugPrint( WL_WARNING, "Q3_SetPlayerTeam: Not in MP ATM, let a programmer (ideally Rich) know if you need it\n");
		Q3_SetPlayerTeam( entID, (char *) data );
		return qtrue;
//[/CoOp]
//[/SuperDindon]
		break;

	case SET_ENEMY_TEAM:
//[CoOp]
//[SuperDindon]
		//G_DebugPrint( WL_WARNING, "Q3_SetEnemyTeam: NOT SUPPORTED IN MP\n");
		Q3_SetEnemyTeam( entID, (char *) data );
		return qtrue;
//[/CoOp]
//[/SuperDindon]
		break;

	case SET_HEALTH:
		int_data = atoi((char *) data);
		Q3_SetHealth( entID, int_data );
		break;

	case SET_ARMOR:
		int_data = atoi((char *) data);
		Q3_SetArmor( entID, int_data );
		break;

	case SET_BEHAVIOR_STATE:
		if( !Q3_SetBState( entID, (char *) data ) )
		{
			trap_ICARUS_TaskIDSet( ent, TID_BSTATE, taskID );
			return qfalse;//don't complete
		}
		break;

	case SET_DEFAULT_BSTATE:
		Q3_SetDefaultBState( entID, (char *) data );
		break;

	case SET_TEMP_BSTATE:
		if( !Q3_SetTempBState( entID, (char *) data ) )
		{
			trap_ICARUS_TaskIDSet( ent, TID_BSTATE, taskID );
			return qfalse;//don't complete
		}
		break;

	case SET_CAPTURE:
		Q3_SetCaptureGoal( entID, (char *) data );
		break;

	case SET_DPITCH://FIXME: make these set tempBehavior to BS_FACE and await completion?  Or set lockedDesiredPitch/Yaw and aimTime?
		float_data = atof((char *) data);
		if (Q3_SetDPitch( entID, float_data )) {
			trap_ICARUS_TaskIDSet( ent, TID_ANGLE_FACE, taskID );
			return qfalse;
		}
		break;

	case SET_DYAW:
		float_data = atof((char *) data);
		if (Q3_SetDYaw( entID, float_data )) {
			trap_ICARUS_TaskIDSet( ent, TID_ANGLE_FACE, taskID );
			return qfalse;
		}
		break;

	case SET_EVENT:
		Q3_SetEvent( entID, (char *) data );
		break;

	case SET_VIEWTARGET:
		if (Q3_SetViewTarget( entID, (char *) data )) {
			trap_ICARUS_TaskIDSet( ent, TID_ANGLE_FACE, taskID );
			return qfalse;
		}
		break;

	case SET_WATCHTARGET:
		Q3_SetWatchTarget( entID, (char *) data );
		break;

	case SET_VIEWENTITY:
		Q3_SetViewEntity( entID, (char *) data );
		break;

	case SET_LOOPSOUND:
		Q3_SetLoopSound( entID, (char *) data );
		break;

	case SET_ICARUS_FREEZE:
	case SET_ICARUS_UNFREEZE:
		Q3_SetICARUSFreeze( entID, (char *) data, (qboolean)(toSet==SET_ICARUS_FREEZE) );
		break;

	case SET_WEAPON:
		Q3_SetWeapon ( entID, (char *) data);
		break;

	case SET_ITEM:
		Q3_SetItem ( entID, (char *) data);
		break;

	case SET_WALKSPEED:
		int_data = atoi((char *) data);
		Q3_SetWalkSpeed ( entID, int_data);
		break;

	case SET_RUNSPEED:
		int_data = atoi((char *) data);
		Q3_SetRunSpeed ( entID, int_data);
		break;

	case SET_WIDTH:
		int_data = atoi((char *) data);
		Q3_SetWidth( entID, int_data );
		return qfalse;
		break;

	case SET_YAWSPEED:
		float_data = atof((char *) data);
		Q3_SetYawSpeed ( entID, float_data);
		break;

	case SET_AGGRESSION:
		int_data = atoi((char *) data);
		Q3_SetAggression ( entID, int_data);
		break;

	case SET_AIM:
		int_data = atoi((char *) data);
		Q3_SetAim ( entID, int_data);
		break;

	case SET_FRICTION:
		int_data = atoi((char *) data);
		Q3_SetFriction ( entID, int_data);
		break;

	case SET_GRAVITY:
		float_data = atof((char *) data);
		Q3_SetGravity ( entID, float_data);
		break;

	case SET_WAIT:
		float_data = atof((char *) data);
		Q3_SetWait( entID, float_data);
		break;

	case SET_FOLLOWDIST:
		float_data = atof((char *) data);
		Q3_SetFollowDist( entID, float_data);
		break;

	case SET_SCALE:
		float_data = atof((char *) data);
		Q3_SetScale( entID, float_data);
		break;

	//[CoOp]
	case SET_RENDER_CULL_RADIUS:
		float_data = atof((char *) data);
		Q3_SetRenderCullRadius(entID, float_data);
		break;
	//[/CoOp]

	case SET_COUNT:
		Q3_SetCount( entID, (char *) data);
		break;

	case SET_SHOT_SPACING:
		int_data = atoi((char *) data);
		Q3_SetShotSpacing( entID, int_data );
		break;

	case SET_IGNOREPAIN:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetIgnorePain( entID, qtrue);
		else if(!Q_stricmp("false", ((char *)data)))
			Q3_SetIgnorePain( entID, qfalse);
		break;

	case SET_IGNOREENEMIES:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetIgnoreEnemies( entID, qtrue);
		else if(!Q_stricmp("false", ((char *)data)))
			Q3_SetIgnoreEnemies( entID, qfalse);
		break;

	case SET_IGNOREALERTS:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetIgnoreAlerts( entID, qtrue);
		else if(!Q_stricmp("false", ((char *)data)))
			Q3_SetIgnoreAlerts( entID, qfalse);
		break;
		
	case SET_DONTSHOOT:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetDontShoot( entID, qtrue);
		else if(!Q_stricmp("false", ((char *)data)))
			Q3_SetDontShoot( entID, qfalse);
		break;
	
	case SET_DONTFIRE:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetDontFire( entID, qtrue);
		else if(!Q_stricmp("false", ((char *)data)))
			Q3_SetDontFire( entID, qfalse);
		break;

	case SET_LOCKED_ENEMY:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetLockedEnemy( entID, qtrue);
		else if(!Q_stricmp("false", ((char *)data)))
			Q3_SetLockedEnemy( entID, qfalse);
		break;

	case SET_NOTARGET:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetNoTarget( entID, qtrue);
		else if(!Q_stricmp("false", ((char *)data)))
			Q3_SetNoTarget( entID, qfalse);
		break;

	case SET_LEAN:
		G_DebugPrint( WL_WARNING, "SET_LEAN NOT SUPPORTED IN MP\n" );
		break;

	case SET_SHOOTDIST:
		float_data = atof((char *) data);
		Q3_SetShootDist( entID, float_data );
		break;

	case SET_TIMESCALE:
		Q3_SetTimeScale( entID, (char *) data );
		break;

	case SET_VISRANGE:
		float_data = atof((char *) data);
		Q3_SetVisrange( entID, float_data );
		break;
	
	case SET_EARSHOT:
		float_data = atof((char *) data);
		Q3_SetEarshot( entID, float_data );
		break;
	
	case SET_VIGILANCE:
		float_data = atof((char *) data);
		Q3_SetVigilance( entID, float_data );
		break;
	
	case SET_VFOV:
		int_data = atoi((char *) data);
		Q3_SetVFOV( entID, int_data );
		break;

	case SET_HFOV:
		int_data = atoi((char *) data);
		Q3_SetHFOV( entID, int_data );
		break;

	case SET_TARGETNAME:
		Q3_SetTargetName( entID, (char *) data );
		break;

	case SET_TARGET:
		Q3_SetTarget( entID, (char *) data );
		break;

	case SET_TARGET2:
		Q3_SetTarget2( entID, (char *) data );
		break;
	
	case SET_LOCATION:
		if ( !Q3_SetLocation( entID, (char *) data ) )
		{
			trap_ICARUS_TaskIDSet( ent, TID_LOCATION, taskID );
			return qfalse;
		}
		break;

	case SET_PAINTARGET:
		Q3_SetPainTarget( entID, (char *) data );
		break;

	case SET_DEFEND_TARGET:
		G_DebugPrint( WL_WARNING, "Q3_SetDefendTarget unimplemented\n", entID );
		//Q3_SetEnemy( entID, (char *) data);
		break;

	case SET_PARM1:
	case SET_PARM2:
	case SET_PARM3:
	case SET_PARM4:
	case SET_PARM5:
	case SET_PARM6:
	case SET_PARM7:
	case SET_PARM8:
	case SET_PARM9:
	case SET_PARM10:
	case SET_PARM11:
	case SET_PARM12:
	case SET_PARM13:
	case SET_PARM14:
	case SET_PARM15:
	case SET_PARM16:
		Q3_SetParm( entID, (toSet-SET_PARM1), (char *) data );
		break;

	case SET_SPAWNSCRIPT:
	case SET_USESCRIPT:
	case SET_AWAKESCRIPT:
	case SET_ANGERSCRIPT:
	case SET_ATTACKSCRIPT:
	case SET_VICTORYSCRIPT:
	case SET_PAINSCRIPT:
	case SET_FLEESCRIPT:
	case SET_DEATHSCRIPT:
	case SET_DELAYEDSCRIPT:
	case SET_BLOCKEDSCRIPT:
	case SET_FFIRESCRIPT:
	case SET_FFDEATHSCRIPT:
	case SET_MINDTRICKSCRIPT:
		if( !Q3_SetBehaviorSet(entID, toSet, (char *) data) )
			G_DebugPrint( WL_ERROR, "Q3_SetBehaviorSet: Invalid bSet %s\n", type_name );
		break;

	case SET_NO_MINDTRICK:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetNoMindTrick( entID, qtrue);
		else
			Q3_SetNoMindTrick( entID, qfalse);
		break;

	case SET_CINEMATIC_SKIPSCRIPT :
		Q3_SetCinematicSkipScript((char *) data);
		break;


	case SET_DELAYSCRIPTTIME:
		int_data = atoi((char *) data);
		Q3_SetDelayScriptTime( entID, int_data );
		break;

	case SET_CROUCHED:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetCrouched( entID, qtrue);
		else
			Q3_SetCrouched( entID, qfalse);
		break;

	case SET_WALKING:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetWalking( entID, qtrue);	
		else
			Q3_SetWalking( entID, qfalse);	
		break;

	case SET_RUNNING:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetRunning( entID, qtrue);	
		else
			Q3_SetRunning( entID, qfalse);	
		break;

	case SET_CHASE_ENEMIES:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetChaseEnemies( entID, qtrue);	
		else
			Q3_SetChaseEnemies( entID, qfalse);	
		break;

	case SET_LOOK_FOR_ENEMIES:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetLookForEnemies( entID, qtrue);	
		else
			Q3_SetLookForEnemies( entID, qfalse);	
		break;

	case SET_FACE_MOVE_DIR:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetFaceMoveDir( entID, qtrue);	
		else
			Q3_SetFaceMoveDir( entID, qfalse);	
		break;

	case SET_ALT_FIRE:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetAltFire( entID, qtrue);	
		else
			Q3_SetAltFire( entID, qfalse);	
		break;

	case SET_DONT_FLEE:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetDontFlee( entID, qtrue);	
		else
			Q3_SetDontFlee( entID, qfalse);	
		break;

	case SET_FORCED_MARCH:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetForcedMarch( entID, qtrue);	
		else
			Q3_SetForcedMarch( entID, qfalse);	
		break;

	case SET_NO_RESPONSE:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetNoResponse( entID, qtrue);	
		else
			Q3_SetNoResponse( entID, qfalse);	
		break;

	case SET_NO_COMBAT_TALK:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetCombatTalk( entID, qtrue);	
		else
			Q3_SetCombatTalk( entID, qfalse);	
		break;

	case SET_NO_ALERT_TALK:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetAlertTalk( entID, qtrue);	
		else
			Q3_SetAlertTalk( entID, qfalse);	
		break;

	case SET_USE_CP_NEAREST:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetUseCpNearest( entID, qtrue);	
		else
			Q3_SetUseCpNearest( entID, qfalse);	
		break;

	case SET_NO_FORCE:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetNoForce( entID, qtrue);	
		else
			Q3_SetNoForce( entID, qfalse);	
		break;

	case SET_NO_ACROBATICS:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetNoAcrobatics( entID, qtrue);	
		else
			Q3_SetNoAcrobatics( entID, qfalse);	
		break;

	case SET_USE_SUBTITLES:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetUseSubtitles( entID, qtrue);	
		else
			Q3_SetUseSubtitles( entID, qfalse);	
		break;

	case SET_NO_FALLTODEATH:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetNoFallToDeath( entID, qtrue);	
		else
			Q3_SetNoFallToDeath( entID, qfalse);	
		break;

	case SET_DISMEMBERABLE:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetDismemberable( entID, qtrue);	
		else
			Q3_SetDismemberable( entID, qfalse);	
		break;

	case SET_MORELIGHT:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetMoreLight( entID, qtrue);	
		else
			Q3_SetMoreLight( entID, qfalse);	
		break;


	case SET_TREASONED:
		G_DebugPrint( WL_VERBOSE, "SET_TREASONED is disabled, do not use\n" );
		/*
		G_TeamRetaliation( NULL, SV_GentityNum(0), qfalse );
		ffireLevel = FFIRE_LEVEL_RETALIATION;
		*/
		break;

	case SET_UNDYING:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetUndying( entID, qtrue);	
		else
			Q3_SetUndying( entID, qfalse);	
		break;

	case SET_INVINCIBLE:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetInvincible( entID, qtrue);	
		else
			Q3_SetInvincible( entID, qfalse);	
		break;

	case SET_NOAVOID:
		if(!Q_stricmp("true", ((char *)data)))
			Q3_SetNoAvoid( entID, qtrue);	
		else
			Q3_SetNoAvoid( entID, qfalse);	
		break;

	case SET_SOLID:
		if(!Q_stricmp("true", ((char *)data)))
		{
			if ( !Q3_SetSolid( entID, qtrue) )
			{
				trap_ICARUS_TaskIDSet( ent, TID_RESIZE, taskID );
				return qfalse;
			}
		}
		else
		{
			Q3_SetSolid( entID, qfalse);
		}
		break;

	case SET_INVISIBLE:
		if( !Q_stricmp("true", ((char *)data)) )
			Q3_SetInvisible( entID, qtrue );
		else
			Q3_SetInvisible( entID, qfalse );
		break;

	case SET_VAMPIRE:
		if( !Q_stricmp("true", ((char *)data)) )
			Q3_SetVampire( entID, qtrue );
		else
			Q3_SetVampire( entID, qfalse );
		break;

	case SET_FORCE_INVINCIBLE:
		if( !Q_stricmp("true", ((char *)data)) )
			Q3_SetForceInvincible( entID, qtrue );
		else
			Q3_SetForceInvincible( entID, qfalse );
		break;

	case SET_GREET_ALLIES:
		if( !Q_stricmp("true", ((char *)data)) )
			Q3_SetGreetAllies( entID, qtrue );
		else
			Q3_SetGreetAllies( entID, qfalse );
		break;

	case SET_PLAYER_LOCKED:
		if( !Q_stricmp("true", ((char *)data)) )
			Q3_SetPlayerLocked( entID, qtrue );
		else
			Q3_SetPlayerLocked( entID, qfalse );
		break;
		
	case SET_LOCK_PLAYER_WEAPONS:
		if( !Q_stricmp("true", ((char *)data)) )
			Q3_SetLockPlayerWeapons( entID, qtrue );
		else
			Q3_SetLockPlayerWeapons( entID, qfalse );
		break;

	case SET_NO_IMPACT_DAMAGE:
		if( !Q_stricmp("true", ((char *)data)) )
			Q3_SetNoImpactDamage( entID, qtrue );
		else
			Q3_SetNoImpactDamage( entID, qfalse );
		break;

	case SET_FORWARDMOVE:
		int_data = atoi((char *) data);
		Q3_SetForwardMove( entID, int_data);	
		break;

	case SET_RIGHTMOVE:
		int_data = atoi((char *) data);
		Q3_SetRightMove( entID, int_data);	
		break;

	case SET_LOCKYAW:
		Q3_SetLockAngle( entID, data);	
		break;
	
	case SET_CAMERA_GROUP:
		Q3_CameraGroup(entID, (char *)data);
		break;
	case SET_CAMERA_GROUP_Z_OFS:
		float_data = atof((char *) data);
		Q3_CameraGroupZOfs( float_data );
		break;
	case SET_CAMERA_GROUP_TAG:
		Q3_CameraGroupTag( (char *)data );
		break;

	//FIXME: put these into camera commands
	case SET_LOOK_TARGET:
		Q3_LookTarget(entID, (char *)data);
		break;

	case SET_ADDRHANDBOLT_MODEL:
		Q3_AddRHandModel(entID, (char *)data);
		break;

	case SET_REMOVERHANDBOLT_MODEL:
		Q3_RemoveRHandModel(entID, (char *)data);
		break;

	case SET_ADDLHANDBOLT_MODEL:
		Q3_AddLHandModel(entID, (char *)data);
		break;

	case SET_REMOVELHANDBOLT_MODEL:
		Q3_RemoveLHandModel(entID, (char *)data);
		break;

	case SET_FACEEYESCLOSED:
	case SET_FACEEYESOPENED:
	case SET_FACEAUX:
	case SET_FACEBLINK:
	case SET_FACEBLINKFROWN:
	case SET_FACEFROWN:
	case SET_FACENORMAL:
		float_data = atof((char *) data);
		Q3_Face(entID, toSet, float_data);
		break;

	case SET_SCROLLTEXT:
		Q3_ScrollText( (char *)data );	
		break;

	case SET_LCARSTEXT:
		Q3_LCARSText( (char *)data );	
		break;

	case SET_CAPTIONTEXTCOLOR:
		Q3_SetCaptionTextColor ( (char *)data );	
		break;
	case SET_CENTERTEXTCOLOR:
		Q3_SetCenterTextColor ( (char *)data );	
		break;
	case SET_SCROLLTEXTCOLOR:
		Q3_SetScrollTextColor ( (char *)data );	
		break;

	case SET_PLAYER_USABLE:
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetPlayerUsable(entID, qtrue);
		}
		else
		{
			Q3_SetPlayerUsable(entID, qfalse);
		}
		break;

	case SET_STARTFRAME:
		int_data = atoi((char *) data);
		Q3_SetStartFrame(entID, int_data);
		break;
	
	case SET_ENDFRAME:
		int_data = atoi((char *) data);
		if (ent->client || int_data < 0) return qtrue;
		Q3_SetEndFrame(entID, int_data);
		if (ent->s.frame == ent->endFrame) return qtrue;
		trap_ICARUS_TaskIDSet( ent, TID_ANIM_BOTH, taskID );
		return qfalse;
		break;

	case SET_ANIMFRAME:
		int_data = atoi((char *) data);
		Q3_SetAnimFrame(entID, int_data);
		return qtrue;
		break;
		
	case SET_LOOP_ANIM:
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetLoopAnim(entID, qtrue);
		}
		else
		{
			Q3_SetLoopAnim(entID, qfalse);
		}
		break;

	case SET_INTERFACE:
		scriptInterface = Q_stricmp(data, "false") != 0 && strcmp(data, "0") != 0;
		trap_SendServerCommand(-1, va("spInterface %d", scriptInterface));
		break;
	case SET_SHIELDS:
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetShields(entID, qtrue);
		}
		else
		{
			Q3_SetShields(entID, qfalse);
		}
		break;
	
	case SET_SABERACTIVE:
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetSaberActive( entID, qtrue );
		}
		else
		{
			Q3_SetSaberActive( entID, qfalse );
		}
		break;

	case SET_ADJUST_AREA_PORTALS:
	//[CoOp]
	//[SPPortCompleted]
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetAdjustAreaPortals( entID, qtrue );
		}
		else
		{
			Q3_SetAdjustAreaPortals( entID, qfalse );
		}
		//G_DebugPrint( WL_WARNING, "Q3_SetAdjustAreaPortals: NOT SUPPORTED IN MP\n");
	//[/SPPortCompleted]
	//[/CoOp]
		break;
	
	case SET_DMG_BY_HEAVY_WEAP_ONLY:
	//[CoOp]
	//[SPPortCompleted]
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetDmgByHeavyWeapOnly( entID, qtrue );
		}
		else
		{
			Q3_SetDmgByHeavyWeapOnly( entID, qfalse );
		}
		//G_DebugPrint( WL_WARNING, "Q3_SetDmgByHeavyWeapOnly: NOT SUPPORTED IN MP\n");
	//[/SPPortCompleted]
	//[/CoOp]
		break;

	case SET_SHIELDED:
	//[CoOp]
	//[SPPortCompleted]
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetShielded( entID, qtrue );
		}
		else
		{
			Q3_SetShielded( entID, qfalse );
		}
		//G_DebugPrint( WL_WARNING, "Q3_SetShielded: NOT SUPPORTED IN MP\n");
	//[/SPPortCompleted]
	//[/CoOp]
		break;

	case SET_NO_GROUPS:
	//[CoOp]
	//[SPPortCompleted]
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetNoGroups( entID, qtrue );
		}
		else
		{
			Q3_SetNoGroups( entID, qfalse );
		}
		//G_DebugPrint( WL_WARNING, "Q3_SetNoGroups: NOT SUPPORTED IN MP\n");
	//[/SPPortCompleted]
	//[/CoOp]
		break;

	case SET_FIRE_WEAPON:
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetFireWeapon( entID, qtrue);
		}
		else if(!Q_stricmp("false", ((char *)data)))
		{
			Q3_SetFireWeapon( entID, qfalse);
		}
		break;
	//[CoOp]
	//[SPPortCompleted]
	case SET_SAFE_REMOVE:
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetSafeRemove( entID, qtrue);
		}
		else if(!Q_stricmp("false", ((char *)data)))
		{
			Q3_SetSafeRemove( entID, qfalse);
		}
		break;
	//[/SPPortCompleted]
	//[/CoOp]

	case SET_INACTIVE:
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetInactive( entID, qtrue);
		}
		else if(!Q_stricmp("false", ((char *)data)))
		{
			Q3_SetInactive( entID, qfalse);
		}
		else if(!Q_stricmp("unlocked", ((char *)data)))
		{
			UnLockDoors(&g_entities[entID]);
		}
		else if(!Q_stricmp("locked", ((char *)data)))
		{
			LockDoors(&g_entities[entID]);
		}
		break;
	case SET_END_SCREENDISSOLVE:
		ICam_Fade(colorClear, colorBlack, 2000);
		break;
	case SET_MISSION_STATUS_SCREEN:
		G_CampaignMissionStatus(Q_stricmp(data, "false") != 0 && strcmp(data, "0") != 0);
		break;
	case SET_FUNC_USABLE_VISIBLE:
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetFuncUsableVisible( entID, qtrue);
		}
		else if(!Q_stricmp("false", ((char *)data)))
		{
			Q3_SetFuncUsableVisible( entID, qfalse);
		}
		break;

	case SET_NO_KNOCKBACK:
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetNoKnockback(entID, qtrue);
		}
		else
		{
			Q3_SetNoKnockback(entID, qfalse);
		}
		break;

	case SET_VIDEO_PLAY:
		Q3_PlayCampaignVideo(data);
		break;
	case SET_VIDEO_FADE_IN:
		//[CoOp]
		//uh for now we're just going to use the camera fade code.
		ICam_Fade( colorClear, colorBlack, 2000);
		//G_DebugPrint( WL_WARNING, "SET_VIDEO_FADE_IN: NOT SUPPORTED IN MP\n");
		//[/CoOp]
		break;

	case SET_VIDEO_FADE_OUT:
		//[CoOp]
		//uh for now we're just going to use the camera fade code.
		ICam_Fade( colorBlack, colorClear, 2000);
		//G_DebugPrint( WL_WARNING, "SET_VIDEO_FADE_OUT: NOT SUPPORTED IN MP\n");
		//[/CoOp]
		break;
	case SET_REMOVE_TARGET:
		Q3_SetRemoveTarget( entID, (const char *) data );
		break;

	case SET_LOADGAME:
		//gi.SendConsoleCommand( va("load %s\n", (const char *) data ) );
		G_DebugPrint( WL_WARNING, "SET_LOADGAME: NOT SUPPORTED IN MP\n");
		break;

	case SET_MENU_SCREEN:
		//UI_SetActiveMenu( (const char *) data );
		break;

	case SET_OBJECTIVE_SHOW:
		G_CampaignObjective(data, 1);
		break;
	case SET_OBJECTIVE_HIDE:
		G_CampaignObjective(data, 2);
		break;
	case SET_OBJECTIVE_SUCCEEDED:
		G_CampaignObjective(data, 3);
		break;
	case SET_OBJECTIVE_FAILED:
		G_CampaignObjective(data, 4);
		break;
	case SET_OBJECTIVE_CLEARALL:
		G_CampaignClearObjectives();
		break;
	case SET_MISSIONFAILED:
		G_CampaignMissionStatusText(data);
		G_CampaignMissionFailed();
		break;
	case SET_MISSIONSTATUSTEXT:
		G_CampaignMissionStatusText(data);
		break;
	case SET_MISSIONSTATUSTIME:
		G_CampaignMissionStatusTime(atoi(data));
		break;
	case SET_CLOSINGCREDITS:
		G_CampaignCredits();
		break;
	case SET_SKILL:
//		//can never be set
		break;

	case SET_FULLNAME:
		Q3_SetFullName( entID, (char *) data );
		break;

	case SET_DISABLE_SHADER_ANIM:
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetDisableShaderAnims( entID, qtrue);
		}
		else
		{
			Q3_SetDisableShaderAnims( entID, qfalse);
		}
		break;

	case SET_SHADER_ANIM:
		if(!Q_stricmp("true", ((char *)data)))
		{
			Q3_SetShaderAnim( entID, qtrue);
		}
		else
		{
			Q3_SetShaderAnim( entID, qfalse);
		}
		break;

	case SET_MUSIC_STATE:
		Q3_SetMusicState( (char *) data );
		break;

	case SET_CLEAN_DAMAGING_ENTS:
		Q3_SetCleanDamagingEnts();
		break;

	case SET_HUD:
		scriptHUD = Q_stricmp(data, "false") != 0 && strcmp(data, "0") != 0;
		trap_SendServerCommand(-1, va("spHud %d", scriptHUD));
		break;
	case SET_NO_PVS_CULL:
		Q3_SetBroadcast( entID, (qboolean)(Q_stricmp("true",(char*)data)==0) );
		break;

	case SET_FORCE_PULL:
		Q3_SetForcePower( entID, FP_PULL, (qboolean)(Q_stricmp("true",(char*)data)==0) );
		break;

	case SET_FORCE_PROTECT:
		Q3_SetForcePower( entID, FP_PROTECT, (qboolean)(Q_stricmp("true",(char*)data)==0) );
		break;

	case SET_WINTER_GEAR:		
		int_data = (qboolean)(Q_stricmp("true",(char*)data)==0);
		if(WinterGear != int_data)
		{////toggle the winter gear varible.
			WinterGear = int_data;

			//update the models for all the players
			for ( int_data = 0 ; int_data < level.maxclients ; int_data++ )
			{
				ClientUserinfoChanged(int_data);
			}
	
			//make sure the given ent changes gear if they are an NPC
			if(ent->NPC && ent->NPC_type && Q_stricmp( ent->NPC_type, "player" ) == 0 )
			{
				ToggleNPCWinterGear(ent);
			}
		}
		break;
	//[CoOp]

	case SET_FORCE_HEAL_LEVEL:
	case SET_FORCE_JUMP_LEVEL:
	case SET_FORCE_SPEED_LEVEL:
	case SET_FORCE_PUSH_LEVEL:
	case SET_FORCE_PULL_LEVEL:
	case SET_FORCE_MINDTRICK_LEVEL:
	case SET_FORCE_GRIP_LEVEL:
	case SET_FORCE_LIGHTNING_LEVEL:
	case SET_SABER_THROW:
	case SET_SABER_DEFENSE:
	case SET_SABER_OFFENSE:
	//[CoOp]
	case SET_FORCE_RAGE_LEVEL:
	case SET_FORCE_PROTECT_LEVEL:
	case SET_FORCE_ABSORB_LEVEL:
	case SET_FORCE_TEAM_HEAL:
	case SET_FORCE_TEAM_FORCE:	
	case SET_FORCE_DRAIN_LEVEL:
	case SET_FORCE_SIGHT_LEVEL:
	//[/CoOp]
		int_data = atoi((char *) data);
		Q3_SetForcePowerLevel( entID, (toSet-SET_FORCE_HEAL_LEVEL), int_data );
		break;
	
	//[CoOp]
	case ENABLE:	//camera enable
		ICam_Enable();
		break;

	case MOVE: // camera move
        if (!ICARUS_ParseTags(entID, data, char_data, sizeof(char_data))) return qtrue;
		if (sscanf(char_data, "%*s %f %f %f %*s %f", &vector_data[0], &vector_data[1], &vector_data[2], &float_data) != 4) {
			G_DebugPrint(WL_WARNING, "Q3_GetVector: Failed to read 4 values for camera move\n");
			return qtrue; // or handle the error as needed
		}
		ICam_Move(vector_data, float_data);
		break;

	case PAN:
        if (!ICARUS_ParseTags(entID, data, char_data, sizeof(char_data))) return qtrue;
		if (sscanf(char_data, "%*s %f %f %f %*s %*s %f %f %f %*s %f",
			&vector_data[0], &vector_data[1], &vector_data[2],
			&vector2_data[0], &vector2_data[1], &vector2_data[2],
			&float_data) != 7) {
			G_DebugPrint(WL_WARNING, "Q3_GetVector: Failed to read 7 values for pan\n");
			return qtrue; // or handle the error as needed
		}
		ICam_Pan(vector_data, vector2_data, float_data);
		break;

	case FADE:
		if (sscanf(char_data, "%*s %f %f %f %*s %f %*s %*s %f %f %f %*s %f %*s %f",
			&color[0], &color[1], &color[2], &color[3],
			&color2[0], &color2[1], &color2[2], &color2[3],
			&float_data) != 9) {
			G_DebugPrint(WL_WARNING, "Q3_GetVector: Failed to read 9 values for fade\n");
			return qtrue; // Or handle the error appropriately
		}
		ICam_Fade(color, color2, float_data);
		break;
	case ZOOM:
		if (sscanf(char_data, "%f %*s %f", &float_data, &float2_data) != 2) {
			G_DebugPrint(WL_WARNING, "Q3_GetVector: Failed to read 2 float values for zoom\n");
			return qtrue; // Or handle the error appropriately
		}
		ICam_Zoom(float_data, float2_data);
		break;

	case DISABLE:
		ICam_Disable();
		break;

	case SHAKE:
		if (sscanf(data, "%f %*s %i", &float_data, &int_data) != 2) {
			G_DebugPrint(WL_WARNING, "Q3_GetVector: Failed to read 2 values for shake\n");
			return qtrue; // Or handle the error appropriately
		}
		ICam_Shake(float_data, int_data);
		break;


	case FOLLOW:
		if (sscanf(data, "%999s %f %*s %f", &char_data[0], &float_data, &float2_data) != 3) {
			G_DebugPrint(WL_WARNING, "Q3_GetVector: Failed to read 3 values for follow\n");
			return qtrue; // Or handle the error appropriately
		}
		RemoveComma(char_data);
		ICam_Follow(char_data, float_data, float2_data);
		break;

	//[/CoOp]
	
	default:
		//G_DebugPrint( WL_ERROR, "Q3_Set: '%s' is not a valid set field\n", type_name );
		//[CoOp]
		//Fixing the declared varible stuff.
		if (!Q_stricmpn(type_name, "SET_", 4))
			G_DebugPrint(WL_WARNING, "Unsupported campaign field: %s\n", type_name);
		else SetVar(type_name, data);
		//trap_ICARUS_SetVar( taskID, entID, type_name, data );
		//[/CoOp]
		break;
	}

	return qtrue;
}


//[CoOp]
extern void WP_SaberRemoveG2Model( gentity_t *saberent );
//server side camera enable
void ICam_Enable(void)
{
	qboolean wasActive = in_camera;
	GCam_Enable();
	if (!wasActive)
	{
		GCam_Send(-1, "reset 0 %f %f %f %f %f %f %f", client_camera.origin[0], client_camera.origin[1], client_camera.origin[2],
			client_camera.angles[0], client_camera.angles[1], client_camera.angles[2], client_camera.FOV);
		GCam_Send(-1, "enable");
	}
}


void G_CampaignStopCinematicSkip(void)
{
	if (skippingCutscene || trap_Cvar_VariableIntegerValue("g_campaignFastForward"))
		trap_Cvar_Set("timescale", "1");
	trap_Cvar_Set("g_campaignFastForward", "0");
	skippingCutscene = qfalse;
}

//camera disable
void ICam_Disable(void)
{
	G_SecurityCameraResetAll();
	GCam_Disable();
	// An authored skip belongs only to the scene that installed it.
	cinematicSkipScript[0] = 0;
	GCam_Send(-1, "disable");
	trap_SendServerCommand(-1, "spCaptionStop");
	G_CampaignStopCinematicSkip();
}

//move camera
void ICam_Move(vec3_t dest, float duration)
{
	GCam_Move(dest, duration);
	GCam_Send(-1, "move %f %f %f %f", dest[0], dest[1], dest[2], duration);
}

void ICam_Pan(vec3_t dest, vec3_t direction, float duration)
{
	GCam_Pan(dest, direction, duration);
	GCam_Send(-1, "pan %f %f %f %f %f %f %f", dest[0], dest[1], dest[2], direction[0], direction[1], direction[2], duration);
}


/*
void CGCam_SetRoll( float roll )
{
	gentity_t *te = G_TempEntity( vec3_origin, EV_CGCAM_ROLL );
	te->s.speed = roll;
}


void CGCam_SetFOV( float FOV )
{
	gentity_t *te = G_TempEntity( vec3_origin, EV_CGCAM_FOV );
	te->s.speed = FOV;
}
*/


void ICam_Zoom(float fov, float duration)
{
	GCam_Zoom(fov, duration);
	GCam_Send(-1, "zoom %f %f", fov, duration);
}


void ICam_Fade(vec4_t source, vec4_t dest, float duration)
{
	GCam_Fade(source, dest, duration);
	GCam_Send(-1, "fade %f %f %f %f %f %f %f %f %f", source[0], source[1], source[2], source[3], dest[0], dest[1], dest[2], dest[3], duration);
}


void ICam_Follow(const char *group, float speed, float initLerp)
{
	int subjects[MAX_CAMERA_GROUP_SUBJECTS], count = 0, i;
	gentity_t *from = NULL;
	char message[512];
	for (i = 0; i < MAX_CAMERA_GROUP_SUBJECTS; ++i) subjects[i] = -1;
	if (group && *group && Q_stricmp(group, "none") && Q_stricmp(group, "null"))
	{
		while ((from = G_Find(from, FOFS(cameraGroup), group)) != NULL && count < MAX_CAMERA_GROUP_SUBJECTS)
			if (from->inuse) subjects[count++] = from->s.number;
	}
	GCam_Follow(subjects, speed, initLerp);
	Com_sprintf(message, sizeof(message), "follow %f %f %d", speed, initLerp, count);
	for (i = 0; i < count; ++i) Q_strcat(message, sizeof(message), va(" %d", subjects[i]));
	GCam_Send(-1, "%s", message);
}


static qboolean ICARUS_ParseTags(int entID, const char *input, char *output, int size)
{
	const char *cursor = input;
	output[0] = 0;
	while (cursor && *cursor)
	{
		const char *tag = strchr(cursor, '$'), *end, *comma;
		char name[MAX_QPATH], replacement[128];
		vec3_t value;
		int length, lookup;
		if (!tag) { if (strlen(cursor) + strlen(output) >= (size_t)size) return qfalse; Q_strcat(output, size, cursor); break; }
		length = tag - cursor;
		if (length + strlen(output) >= (size_t)size) return qfalse;
		strncat(output, cursor, length);
		if (Q_stricmpn(tag, "$tag(", 5)) return qfalse;
		end = strchr(tag + 5, '$'); comma = strchr(tag + 5, ',');
		if (!end || !comma || comma >= end || end == tag + 5 || end[-1] != ')') return qfalse;
		cursor = tag + 5; while (cursor < comma && *cursor == ' ') ++cursor;
		length = comma - cursor; while (length > 0 && cursor[length-1] == ' ') --length;
		if (length < 1 || length >= sizeof(name)) return qfalse;
		memcpy(name, cursor, length); name[length] = 0;
		cursor = comma + 1; while (cursor < end && *cursor == ' ') ++cursor;
		lookup = *cursor == 'A' || *cursor == 'a' ? TYPE_ANGLES : TYPE_ORIGIN;
		if (!Q3_GetTag(entID, name, lookup, value)) return qfalse;
		Com_sprintf(replacement, sizeof(replacement), "< %f %f %f >", value[0], value[1], value[2]);
		if (strlen(replacement) + strlen(output) >= (size_t)size) return qfalse;
		Q_strcat(output, size, replacement);
		cursor = end + 1;
	}
	return qtrue;
}


void ICam_Shake(float intensity, int duration)
{
	GCam_Shake(intensity, duration);
	GCam_Send(-1, "shake %f %d", intensity, duration);
}


//move the "player" script_targetname to whoever is in the lead
void UpdatePlayerScriptTarget(void)
{
	gentity_t *player, *old = NULL;
	if (!BG_IsCooperativeGametype(g_gametype.integer) && !G_UsingSPMapProgression()) return;
	player = G_CampaignPlayer();
	if (!player) return;
	while ((old = G_Find(old, FOFS(script_targetname), "player")) != NULL)
	{
		if (old == player) continue;
		old->script_targetname = NULL;
		if (old->targetname && !Q_stricmp(old->targetname, "player")) old->targetname = NULL;
		if (old->NPC_targetname && !Q_stricmp(old->NPC_targetname, "player")) old->NPC_targetname = NULL;
	}
	player->script_targetname = "player";
	player->targetname = "player";
	player->NPC_targetname = "player";
	// ICARUS resolves names from its own table, not the entity fields.
	trap_ICARUS_AssociateEnt(player);
}


//remove the comma from a char string
void RemoveComma(char *comma)
{
	char *s;
	s = comma;

	while(*s && *s != ',')
	{
		s++;
	}

	if(*s && *s == ',')
	{
		*s = '\0';
	}
}


//This sets weither or not a given entity will always been seen by clients or not.
void Q3_SetBroadcast( int entID, qboolean broadcast )
{
	gentity_t *ent = &g_entities[entID];
	if ( broadcast )
	{
		ent->r.svFlags |= SVF_BROADCAST;
	}
	else
	{
		ent->r.svFlags &= ~SVF_BROADCAST;
	}
}


/*
============
Q3_SetRenderCullRadius
  Description	: allows NPCs to be drawn even when their origin is very far away from their model
  Return type	: static void 
  Argument		: int entID
  Argument		: float float_data (the new radius for render culling)
============
*/
void Q3_SetRenderCullRadius(int entID, float float_data)
{
	gentity_t	*self  = &g_entities[entID];

	if ( !self )
	{
		G_DebugPrint(WL_WARNING, "Q3_SetRenderCullRadius: invalid entID %d\n", entID);
		return;
	}
	
	self->radius = float_data;
}


//find the current name of whatever trigger_location the entity is inside of.  if it's
//inside none of them, return NULL
// Use actual brush contact and search every overlapping location.  A named
// wait must not be masked by a different overlapping trigger (t3_stamp).
static char *Q3_FindLocation(gentity_t *self, const char *name)
{
	gentity_t *hit = NULL;
	vec3_t mins, maxs;
	if (!self || !self->inuse) return NULL;
	VectorAdd(self->r.currentOrigin, self->r.mins, mins);
	VectorAdd(self->r.currentOrigin, self->r.maxs, maxs);
	while ((hit = G_Find(hit, FOFS(classname), "trigger_location")) != NULL) {
		if (!hit->message || !*hit->message || (name && Q_stricmp(name, hit->message))) continue;
		if (trap_EntityContact(mins, maxs, hit)) return hit->message;
	}
	return NULL;
}

static qboolean Q3_AtNamedLocation(gentity_t *self, const char *name)
{
	return Q3_FindLocation(self, name) != NULL ? qtrue : qfalse;
}

char *G_GetLocationForEnt(gentity_t *self)
{
	return Q3_FindLocation(self, NULL);
}


//toggle the forcepower for this entity
//ported from SP.
void Q3_SetForcePower(int entID, int forcePower, qboolean powerOn)
{
	gentity_t *ent;
	extern void ForceLightning(gentity_t *self);
	extern void ForceDrain(gentity_t *self);
	if (entID < 0 || entID >= MAX_GENTITIES || forcePower < 0 || forcePower >= NUM_FORCE_POWERS) return;
	ent = &g_entities[entID];
	if (!ent->inuse || !ent->client) return;
	if (!powerOn) { scriptActors[entID].forcedPowers &= ~(1u << forcePower); WP_ForcePowerStop(ent, (forcePowers_t)forcePower); return; }
	if (forcePower == FP_GRIP || forcePower == FP_LIGHTNING || forcePower == FP_DRAIN || forcePower == FP_SABERTHROW) scriptActors[entID].forcedPowers |= 1u << forcePower;
	// Use the normal force implementation, including OBP's selected skill level,
	// costs and availability. A script action never rewrites a human's profile.
	switch (forcePower)
	{
	case FP_HEAL: ForceHeal(ent); break;
	case FP_SPEED: ForceSpeed(ent, 0); break;
	case FP_PUSH: ForceThrow(ent, qfalse); break;
	case FP_PULL: ForceThrow(ent, qtrue); break;
	case FP_TELEPATHY: ForceTelepathy(ent); break;
	case FP_GRIP: ForceGrip(ent); break;
	case FP_LIGHTNING: ForceLightning(ent); break;
	case FP_RAGE: ForceRage(ent); break;
	case FP_PROTECT: ForceProtect(ent); break;
	case FP_ABSORB: ForceAbsorb(ent); break;
	case FP_DRAIN: ForceDrain(ent); break;
	case FP_SEE: ForceSeeing(ent); break;
	default: break;
	}
}


void ToggleNPCWinterGear(gentity_t* ent)
{//toggles the winter gear for an NPC
	char model[MAX_QPATH];

	if (!ent->s.modelindex)
	{//no model?!
		return;
	}

	//get the model name for this NPC
	trap_GetConfigstring(CS_MODELS + ent->s.modelindex, model, MAX_QPATH);

	if (WinterGear)
	{//use winter gear
		char* skinname = strstr(model, "|");
		if (skinname)
		{//we're using a species player model, try to use their hoth clothes.
			skinname++;  // move past the first '|'
			char* nextPipe = strstr(skinname, "|"); // find the next '|'

			if (nextPipe)
			{//this should always be true for good species skins I think
				Q_strncpyz(nextPipe + 1, "torso_g1|lower_e1", MAX_QPATH - ((nextPipe + 1) - model));
			}

			ent->s.modelindex = G_ModelIndex(model);
		}
	}
}



/*
-------------------------------------------------------------------------------------------
ICARUS Declared Variable Code
-------------------------------------------------------------------------------------------
*/

/*
-------------------------
GetDeclaredVariableFromName
-------------------------
*/
DeclaredVariable_t *GetDeclaredVariableFromName( const char *name ) {
	int i = 0;
	for(i = 0; i < MAX_DECLAREDVARIABLES; i++) {
		if(DeclaredVariables[i].inuse && !strcmp( DeclaredVariables[i].name, name)) {
			return &DeclaredVariables[i];
		}
	}
	return NULL;
}

/*
-------------------------
GetStringDeclaredVariable
-------------------------
*/
int GetStringDeclaredVariable( const char *name, char **value )
{//returns 1 for success; 0 for fail
	DeclaredVariable_t *strVar = GetDeclaredVariableFromName( name );

	if ( strVar != NULL ) {
		*value = strVar->Data;
		return 1;
	}

	G_DebugPrint( WL_ERROR, "ICARUS Declared Variable %s not found!\n", name);
	return 0;
}

/*
-------------------------
GetFloatDeclaredVariable
-------------------------
*/
int GetFloatDeclaredVariable( const char *name, float *value )
{//returns 1 for success; 0 for fail
	DeclaredVariable_t *floatVar = GetDeclaredVariableFromName( name );

	if ( floatVar != NULL ) {
		*value = atof(floatVar->Data);
		return 1;
	}

	G_DebugPrint( WL_ERROR, "ICARUS Declared Variable %s not found!\n", name);
	return 0;
}

/*
-------------------------
GetVectorDeclaredVariable
-------------------------
*/
int GetVectorDeclaredVariable( const char *name, vec3_t value )
{//returns 1 for success; 0 for fail
	DeclaredVariable_t *vectorVar = GetDeclaredVariableFromName( name );

	if ( vectorVar != NULL ) {
		const char *str = vectorVar->Data;

		if ( sscanf ( str, "%f %f %f", &value[0], &value[1], &value[2] ) == 3 ) {
			return 1;
		} else {
			G_DebugPrint( WL_ERROR, "ICARUS Declared Variable %s failed parse vector!\n", name);
			return 0;
		}
	}

	G_DebugPrint( WL_ERROR, "ICARUS Declared Variable %s not found!\n", name);
	return 0;
}

/*
-------------------------
SetVar
-------------------------
*/
void SetVar( const char *type_name, const char *data ) {
	DeclaredVariable_t *var = GetDeclaredVariableFromName( type_name );
	if ( var != NULL ) {
		if ((data[0] == '+' || data[0] == '-') && data[1])
			Com_sprintf(var->Data, sizeof(var->Data), "%g", atof(var->Data) + atof(data));
		else Q_strncpyz(var->Data, data, sizeof(var->Data));
		return;
	} else {
		if ( numDeclaredVariables >= MAX_DECLAREDVARIABLES ) {
			G_DebugPrint( WL_ERROR, "Too many variables already declared, maximum is %d!\n", MAX_DECLAREDVARIABLES );
			return;
		}
		if ( !DeclaredVariables[numDeclaredVariables].inuse ) {
			DeclaredVariable_t *var = &DeclaredVariables[numDeclaredVariables];
			Q_strncpyz(var->name, type_name, sizeof(var->name));
			Q_strncpyz(var->Data, data, sizeof(var->Data));
			var->inuse = qtrue;
			numDeclaredVariables++;
			return;
		}
	}
	G_DebugPrint( WL_ERROR, "ICARUS Declared Variable %s could not be created!\n", type_name );
}

/*
-------------------------------------------------------------------------------------------
End of ICARUS Declared Variable Code
-------------------------------------------------------------------------------------------
*/
//[/CoOp]
// Per-frame completion is authoritative on the server, including spectators
// whose cinematic voice may still be finishing as they leave a mission.
void Q3_CheckTasksCompleted(gentity_t *ent)
{
	if (!ent || !ent->inuse) return;
	if (ent->s.number < level.maxclients) ScriptActorFlushSync(ent->s.number);
	if (trap_ICARUS_TaskIDPending(ent, TID_CHAN_VOICE) && ent->IcarusSoundTime <= level.time)
		trap_ICARUS_TaskIDComplete(ent, TID_CHAN_VOICE);
	if (trap_ICARUS_TaskIDPending(ent, TID_LOCATION) && ent->message)
	{
		if (Q3_AtNamedLocation(ent, ent->message)) trap_ICARUS_TaskIDComplete(ent, TID_LOCATION);
	}
}

void G_CampaignScriptInit(void)
{
	int i;
	G_CampaignStopCinematicSkip();
	memset(campaignMissingAnim, 0, sizeof(campaignMissingAnim));
	player_locked = skippingCutscene = inGameCinematic = qfalse;
	cinematicSkipScript[0] = 0;
	memset(DeclaredVariables, 0, sizeof(DeclaredVariables));
	numDeclaredVariables = 0;
	memset(scriptActors, 0, sizeof(scriptActors));
	memset(playerWeaponOwners, 0, sizeof(playerWeaponOwners));
	scriptGeneration = 0; scriptHUD = scriptInterface = qtrue;
	VectorCopy4(colorWhite, textcolor_caption); VectorCopy4(colorWhite, textcolor_center); VectorCopy4(colorWhite, textcolor_scroll);
	for (i = 0; i < MAX_CLIENTS; ++i) actorSyncCursor[i] = -1;
	for (i = 0; i < level.maxclients; ++i)
	{
		level.clients[i].forced_forwardmove = level.clients[i].forced_rightmove = 0;
		level.clients[i].scriptWeaponsLocked = qfalse;
		level.clients[i].scriptViewEntity = level.clients[i].scriptViewPortal = ENTITYNUM_NONE;
		level.clients[i].scriptViewGeneration = level.clients[i].scriptViewButtons = 0;
	}
	memset(remoteCommands, 0, sizeof(remoteCommands));
	memset(scriptVoiceTimes, 0, sizeof(scriptVoiceTimes)); scriptVoiceTimeCursor = 0;
	GCam_Init();
	G_RoffInit();
}

// Fixed-size primitive records only. Entity references and model/skin resources
// are validated again after the engine has restored the saved world.
void G_SaveScriptState(qboolean reading)
{
	int header[12] = {2, scriptGeneration, numDeclaredVariables, 0, player_locked,
		UseSpawnWeapons, SpawnWeapons, UseSpawnForcePowers, WinterGear, scriptHUD, scriptInterface, g_bCollidableRoffs};
	int i, j, axis, seen = -1;
	vec4_t colors[3];
	unsigned int heldPowers = (1u << FP_GRIP) | (1u << FP_LIGHTNING) | (1u << FP_DRAIN) | (1u << FP_SABERTHROW);
	if (!reading)
	{
		for (i = 0; i < level.num_entities; ++i)
			if (g_entities[i].inuse && (scriptActors[i].changed || scriptActors[i].forcedPowers ||
				(i < level.maxclients && RemoteTarget(&g_entities[i])))) ++header[3];
		VectorCopy4(textcolor_caption, colors[0]); VectorCopy4(textcolor_center, colors[1]); VectorCopy4(textcolor_scroll, colors[2]);
	}
	G_SaveBlock(reading, OBP_SAVE_TAG('S','C','H','D'), header, sizeof(header));
	if (header[0] != 2 || header[1] < 0 || header[2] < 0 || header[2] > MAX_DECLAREDVARIABLES || header[3] < 0 || header[3] > MAX_GENTITIES ||
		(header[4] != 0 && header[4] != 1) || (header[5] != 0 && header[5] != 1) || (header[7] != 0 && header[7] != 1) ||
		(header[8] != 0 && header[8] != 1) || (header[9] != 0 && header[9] != 1) || (header[10] != 0 && header[10] != 1) || (header[11] != 0 && header[11] != 1)) goto invalid;
	G_SaveBlock(reading, OBP_SAVE_TAG('S','C','V','R'), DeclaredVariables, sizeof(DeclaredVariables));
	G_SaveBlock(reading, OBP_SAVE_TAG('S','C','C','L'), colors, sizeof(colors));
	G_SaveBlock(reading, OBP_SAVE_TAG('S','C','S','K'), cinematicSkipScript, sizeof(cinematicSkipScript));
	G_SaveBlock(reading, OBP_SAVE_TAG('S','C','F','P'), SpawnForcePowerLevels, sizeof(SpawnForcePowerLevels));
	if (!memchr(cinematicSkipScript, 0, sizeof(cinematicSkipScript))) goto invalid;
	for (i = 0; i < MAX_DECLAREDVARIABLES; ++i)
	{
		DeclaredVariable_t *var = &DeclaredVariables[i];
		if (!memchr(var->name, 0, sizeof(var->name)) || !memchr(var->Data, 0, sizeof(var->Data)) ||
			var->inuse != (i < header[2]) || (var->inuse && !var->name[0])) goto invalid;
		for (j = 0; j < i && var->inuse; ++j) if (!strcmp(var->name, DeclaredVariables[j].name)) goto invalid;
	}
	for (i = 0; i < 3; ++i) for (j = 0; j < 4; ++j) if (!(colors[i][j] >= 0 && colors[i][j] <= 1)) goto invalid;
	for (i = 0; i < NUM_FORCE_POWERS; ++i) if (SpawnForcePowerLevels[i] < 0 || SpawnForcePowerLevels[i] > FORCE_LEVEL_5) goto invalid;
	if (reading) {
		memset(scriptActors, 0, sizeof(scriptActors));
		memset(playerWeaponOwners, 0, sizeof(playerWeaponOwners));
	}
	for (i = 0; i < header[3]; ++i)
	{
		int reference[2];
		scriptActorState_t state;
		if (!reading)
		{
			for (++seen; seen < level.num_entities; ++seen)
				if (g_entities[seen].inuse && (scriptActors[seen].changed || scriptActors[seen].forcedPowers ||
					(seen < level.maxclients && RemoteTarget(&g_entities[seen])))) break;
			reference[0] = seen; reference[1] = g_entities[seen].s.userInt2;
			state = scriptActors[seen];
		}
		G_SaveBlock(reading, OBP_SAVE_TAG('S','C','A','R'), reference, sizeof(reference));
		G_SaveBlock(reading, OBP_SAVE_TAG('S','C','A','S'), &state, sizeof(state));
		if (reference[0] < 0 || reference[0] >= level.num_entities || reference[1] <= 0 || reference[1] > header[1] ||
			!g_entities[reference[0]].inuse || g_entities[reference[0]].s.userInt2 != reference[1] ||
			(reading && reference[0] <= seen) || (state.changed & ~4095) || (state.forcedPowers & ~heldPowers) ||
			(state.bladeOff[0] & ~255u) || (state.bladeOff[1] & ~255u) || (state.colorMask & ~65535u) ||
			(state.light != 0 && state.light != 1) || (state.noAngles != 0 && state.noAngles != 1) ||
			(state.noDismember != 0 && state.noDismember != 1) || (state.lockedYaw != 0 && state.lockedYaw != 1) ||
			!(state.lockYaw >= 0 && state.lockYaw <= 360)) goto invalid;
		for (axis = 0; axis < 3; ++axis) if (!(state.viewAngles[axis] >= -360000 && state.viewAngles[axis] <= 360000)) goto invalid;
		for (j = 0; j < 2; ++j)
		{
			if (!memchr(state.hand[j], 0, sizeof(state.hand[j])) || (state.hand[j][0] && !ScriptResourceName(state.hand[j]))) goto invalid;
			for (axis = 0; axis < MAX_BLADES; ++axis) if (state.bladeColor[j][axis] < 0 || state.bladeColor[j][axis] >= NUM_SABER_COLORS) goto invalid;
		}
		if (!memchr(state.skin, 0, sizeof(state.skin)) || (state.skin[0] && !ScriptResourceName(state.skin))) goto invalid;
		if (state.changed & ACTOR_FACE)
		{
			if (state.faceUntil < 0) goto invalid;
			switch (state.face)
			{
			case SET_FACEAUX: case SET_FACEBLINK: case SET_FACEBLINKFROWN: case SET_FACEFROWN: case SET_FACENORMAL:
			case SET_FACESMILE: case SET_FACEGLAD: case SET_FACEHAPPY: case SET_FACESHOCKED: break;
			default: goto invalid;
			}
		}
		if ((state.changed & ACTOR_EYES) && state.eyes != SET_FACEEYESCLOSED && state.eyes != SET_FACEEYESOPENED) goto invalid;
		if (reading) { seen = reference[0]; scriptActors[seen] = state; }
	}
	if (reading)
	{
		scriptGeneration = header[1]; numDeclaredVariables = header[2]; player_locked = header[4];
		UseSpawnWeapons = header[5]; SpawnWeapons = header[6]; UseSpawnForcePowers = header[7]; WinterGear = header[8];
		scriptHUD = header[9]; scriptInterface = header[10]; g_bCollidableRoffs = header[11];
		VectorCopy4(colors[0], textcolor_caption); VectorCopy4(colors[1], textcolor_center); VectorCopy4(colors[2], textcolor_scroll);
		skippingCutscene = inGameCinematic = qfalse;
		memset(remoteCommands, 0, sizeof(remoteCommands));
		for (i = 0; i < MAX_CLIENTS; ++i) actorSyncCursor[i] = -1;
		for (i = 0; i < level.num_entities; ++i) if (g_entities[i].inuse && (g_entities[i].s.userInt2 < 0 || g_entities[i].s.userInt2 > scriptGeneration)) goto invalid;
		for (i = 0; i < level.maxclients; ++i)
		{
			gentity_t *owner = &g_entities[i], *target = RemoteTarget(owner);
			if (target)
			{
				int portal = owner->client->scriptViewPortal;
				if (portal < MAX_CLIENTS || portal >= ENTITYNUM_WORLD || !g_entities[portal].inuse ||
					!g_entities[portal].classname || strcmp(g_entities[portal].classname, "script_view_portal") ||
					g_entities[portal].r.ownerNum != i || g_entities[portal].count != owner->s.userInt2) goto invalid;
				if (G_IsPanelTurret(target)) target->genericValue2 = 1; /* rebase physical input after load */
				else for (axis = 0; axis < 3; ++axis) remoteCommands[i].angles[axis] = ANGLE2SHORT(target->client->ps.viewangles[axis]) - owner->client->ps.delta_angles[axis];
			}
			else if (owner->client && owner->client->scriptViewEntity >= MAX_CLIENTS && owner->client->scriptViewEntity < ENTITYNUM_WORLD)
				Q3_RemoteViewRelease(owner);
		}
	}
	return;
invalid:
	trap_Error("Invalid campaign script save state");
}

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_g_ICARUScb
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_g_ICARUScb
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */

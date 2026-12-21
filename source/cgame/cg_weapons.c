// Copyright (C) 1999-2000 Id Software, Inc.
//
// cg_weapons.c -- events and effects dealing with weapons
#include "cg_local.h"
#include "../qcommon/obp_hud_layout.h"
#include "fx_local.h"

// Vehicle weapon assets may be registered lazily by bg_vehicleLoad.c.
extern void BG_EnsureVehWeaponAssetsLoaded( int weaponIndex );

extern vec4_t	bluehudtint;
extern void CG_InvalidateHolsteredWeaponModelsForClient( int clientNum );

// ------------------------------------------------------------
// Dual view-weapon recoil sync helpers
// ------------------------------------------------------------
// We keep the dual-fire viewmodel recoil state entirely in cgame (static arrays)
// so it stays synchronized to EV_FIRE_WEAPON events (which are driven by
// fireTime/altFireTime in game), without requiring changes to centity_t.
static int s_dualMuzzleFlashTime[MAX_GENTITIES][2]; // [entnum][0]=right, [entnum][1]=left
/* Last actually rendered barrel point. Per view and hand, never an
 * inferred offset or the other pistol's last flash. */
typedef struct {
	vec3_t origin;
	int time, weapon, option;
	qboolean valid;
} obpMuzzleSample_t;
static obpMuzzleSample_t s_obpMuzzleSamples[MAX_GENTITIES][2][2];

static void CG_OBP_RecordVisualMuzzle(const centity_t *cent, qboolean thirdPerson,
	qboolean left, const vec3_t origin)
{
	int n = cent->currentState.number;
	obpMuzzleSample_t *sample;
	if (n < 0 || n >= ENTITYNUM_WORLD) return;
	sample = &s_obpMuzzleSamples[n][thirdPerson ? 1 : 0][left ? 1 : 0];
	VectorCopy(origin, sample->origin);
	sample->time = cg.time;
	sample->weapon = cent->currentState.weapon;
	sample->option = cent->currentState.eFlags2 & EF2_WP_OPTION_MASK;
	sample->valid = qtrue;
}

qboolean CG_OBP_GetVisualMuzzle(int n, int hand, int weapon, int flags, const vec3_t fallback, vec3_t out)
{
	qboolean world;
	obpMuzzleSample_t *sample;
	vec3_t offset;
	if (n < 0 || n >= ENTITYNUM_WORLD || hand < 0 || hand > 1) return qfalse;
	world = n != cg.predictedPlayerState.clientNum || cg.renderingThirdPerson || cg_trueguns.integer;
	/* Scoped first person does not draw the rifle. The server muzzle is
	 * authoritative and must not be replaced by a stale pre-zoom view tag. */
	if (!world && cg.predictedPlayerState.zoomMode) return qfalse;
	sample = &s_obpMuzzleSamples[n][world ? 1 : 0][hand];
	if (!sample->valid || cg.time < sample->time || cg.time - sample->time > 100 ||
		sample->weapon != weapon || sample->option != (flags & EF2_WP_OPTION_MASK)) return qfalse;
	VectorSubtract(sample->origin, fallback, offset);
	if (!(VectorLengthSquared(offset) < 48.0f * 48.0f)) return qfalse;
	VectorCopy(sample->origin, out);
	return qtrue;
}

static byte s_dualFireSide[MAX_GENTITIES];          // toggles 0/1 for alternating
static int s_dualAltMuzzleFlashTime[MAX_GENTITIES][2]; // per-hand alt-fire muzzle flash timing

static int s_weaponOptionFlags[MAX_GENTITIES][MAX_WEAPONS];
static qboolean s_weaponOptionFlagsValid[MAX_GENTITIES][MAX_WEAPONS];
static qboolean s_weaponOptionFlagsAuthoritative[MAX_GENTITIES][MAX_WEAPONS];
static qboolean s_dualWeaponFlags[MAX_GENTITIES][MAX_WEAPONS];
static qboolean s_dualWeaponFlagsValid[MAX_GENTITIES][MAX_WEAPONS];

#define CG_WEAPON_OPTION_FLAG_MASK EF2_WP_OPTION_MASK


/*
 * OBP R144: mass-gunfire cosmetic budget.
 *
 * Weapon simulation, projectile spawning, damage and fire cadence stay fully
 * authoritative.  Only remote muzzle presentation is allowed to degrade when
 * a pathological number of fire events land in the same rendered frame.
 */
static int s_obpGunfireFrameTime = -1;
static int s_obpGunfireEventsThisFrame = 0;

static void CG_OBP_RecordGunfireEvent( void )
{
	if ( s_obpGunfireFrameTime != cg.time )
	{
		s_obpGunfireFrameTime = cg.time;
		s_obpGunfireEventsThisFrame = 0;
	}
	s_obpGunfireEventsThisFrame++;
}

static int CG_OBP_GunfireEventsThisFrame( void )
{
	return ( s_obpGunfireFrameTime == cg.time ) ? s_obpGunfireEventsThisFrame : 0;
}

static qboolean CG_OBP_CullRemoteMuzzleFlash( const centity_t *cent )
{
	int eventCount = CG_OBP_GunfireEventsThisFrame();
	float distSq;
	int phase;

	/* Staggered automatic fire can stay below 48 events in every render frame
	 * even with 128 active shooters.  Share the cached actor/projectile load
	 * predicate so that distant cosmetic work is still bounded in that case.
	 * This applies only the ordinary-storm tier; local and nearby flashes stay. */
	if (eventCount < OBP_GUNFIRE_STORM_EVENTS_PER_FRAME && CG_OBP_MassFirePresentation())
		eventCount = OBP_GUNFIRE_STORM_EVENTS_PER_FRAME;

	if ( !cent || cent->currentState.number == cg.predictedPlayerState.clientNum ||
		eventCount < OBP_GUNFIRE_STORM_EVENTS_PER_FRAME )
	{
		return qfalse;
	}

	distSq = DistanceSquared( cent->lerpOrigin, cg.refdef.vieworg );
	phase = cent->currentState.number + ( cg.time >> 5 );

	if ( eventCount >= OBP_GUNFIRE_EXTREME_EVENTS_PER_FRAME )
	{
		/* R146 extreme storm: bolts remain visible independently, so expensive
		 * remote Ghoul2 muzzle attachment/FX can be aggressively thinned. */
		if ( distSq > (640.0f * 640.0f) )
			return qtrue;
		if ( distSq > (320.0f * 320.0f) && ( phase & 3 ) )
			return qtrue; // keep one in four
		if ( phase & 1 )
			return qtrue; // keep half even in the dense immediate field
		return qfalse;
	}

	if ( eventCount >= OBP_GUNFIRE_SEVERE_EVENTS_PER_FRAME )
	{
		/* Severe storm: retain every nearby flash, half of the mid-field flashes. */
		if ( distSq > OBP_GUNFIRE_MUZZLE_NEAR_DIST * OBP_GUNFIRE_MUZZLE_NEAR_DIST )
		{
			return qtrue;
		}
		if ( distSq > ( OBP_GUNFIRE_MUZZLE_NEAR_DIST * 0.5f ) *
					 ( OBP_GUNFIRE_MUZZLE_NEAR_DIST * 0.5f ) && ( phase & 1 ) )
		{
			return qtrue;
		}
		return qfalse;
	}

	/* Ordinary storm: only thin mid/far-field flashes. */
	if ( distSq > OBP_GUNFIRE_MUZZLE_FAR_DIST * OBP_GUNFIRE_MUZZLE_FAR_DIST )
	{
		return qtrue;
	}
	if ( distSq > OBP_GUNFIRE_MUZZLE_NEAR_DIST * OBP_GUNFIRE_MUZZLE_NEAR_DIST && ( phase & 1 ) )
	{
		return qtrue;
	}
	return qfalse;
}

static qboolean CG_OBP_AllowMuzzleDlight( const centity_t *cent, const vec3_t origin )
{
	if ( !cent || cent->currentState.number == cg.predictedPlayerState.clientNum ||
		(CG_OBP_GunfireEventsThisFrame() < OBP_GUNFIRE_STORM_EVENTS_PER_FRAME &&
		 !CG_OBP_MassFirePresentation()) )
	{
		return qtrue;
	}
	if ( CG_OBP_GunfireEventsThisFrame() >= OBP_GUNFIRE_EXTREME_EVENTS_PER_FRAME )
	{
		return DistanceSquared( origin, cg.refdef.vieworg ) <= (512.0f * 512.0f);
	}
	return DistanceSquared( origin, cg.refdef.vieworg ) <=
		OBP_GUNFIRE_DLIGHT_DIST * OBP_GUNFIRE_DLIGHT_DIST;
}


static int CG_WeaponOptionFlagsFromIndexChar( char c )
{
	switch (c)
	{
	case '1':
		return EF2_WP_OPTION_2;
	case '2':
		return EF2_WP_OPTION_3;
	case '3':
		return EF2_WP_OPTION_4;
	case '4':
		return EF2_WP_OPTION_5;
	case '5':
		return EF2_WP_OPTION_6;
	default:
		return 0;
	}
}

void CG_SetWeaponOptionFlagsFromConfigString( int clientNum, const char *weaponFlags )
{
	int weapon;
	qboolean changed = qfalse;
	size_t flagCount = weaponFlags ? strlen(weaponFlags) : 0;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}

	for (weapon = WP_NONE + 1; weapon < MAX_WEAPONS; weapon++)
	{
		const int index = weapon - 1;
		const qboolean hasSerializedFlag = ((size_t)index < flagCount) ? qtrue : qfalse;
		const int flags = hasSerializedFlag ? CG_WeaponOptionFlagsFromIndexChar(weaponFlags[index]) : 0;
		/*
		 * A non-zero server value is authoritative for an inactive/holstered
		 * weapon.  A serialized zero is still a valid base-model hint, but it
		 * must not override the live replicated eFlags2 of the weapon currently
		 * in the player's hands.  ClientSpawn can publish the player configstring
		 * before the final profile skill array is restored, so treating every '0'
		 * as authoritative made most third-person weapons fall back to their base
		 * models immediately after spawn.
		 */
		const qboolean authoritative = (hasSerializedFlag && flags != 0) ? qtrue : qfalse;

		if (s_weaponOptionFlags[clientNum][weapon] != flags ||
			s_weaponOptionFlagsValid[clientNum][weapon] != hasSerializedFlag ||
			s_weaponOptionFlagsAuthoritative[clientNum][weapon] != authoritative)
		{
			s_weaponOptionFlags[clientNum][weapon] = flags;
			s_weaponOptionFlagsValid[clientNum][weapon] = hasSerializedFlag;
			s_weaponOptionFlagsAuthoritative[clientNum][weapon] = authoritative;
			changed = qtrue;
		}
	}

	if (changed)
	{
		CG_InvalidateHolsteredWeaponModelsForClient(clientNum);
	}
}

void CG_SetDualWeaponFlagsFromConfigString( int clientNum, const char *dualFlags )
{
	int weapon;
	qboolean changed = qfalse;
	size_t flagCount = dualFlags ? strlen(dualFlags) : 0;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}

	for (weapon = WP_NONE + 1; weapon < MAX_WEAPONS; weapon++)
	{
		const int index = weapon - 1;
		const qboolean hasSerializedFlag = ((size_t)index < flagCount) ? qtrue : qfalse;
		const qboolean dualEnabled = (hasSerializedFlag && dualFlags[index] == '1') ? qtrue : qfalse;

		if (s_dualWeaponFlags[clientNum][weapon] != dualEnabled ||
			s_dualWeaponFlagsValid[clientNum][weapon] != hasSerializedFlag)
		{
			s_dualWeaponFlags[clientNum][weapon] = dualEnabled;
			s_dualWeaponFlagsValid[clientNum][weapon] = hasSerializedFlag;
			changed = qtrue;
		}
	}

	if (changed)
	{
		CG_InvalidateHolsteredWeaponModelsForClient(clientNum);
	}
}

qboolean CG_DualWeaponEnabledForClientWeapon( int clientNum, int weapon )
{
	if (clientNum < 0 || clientNum >= MAX_GENTITIES || weapon <= WP_NONE || weapon >= MAX_WEAPONS)
	{
		return qfalse;
	}

	if (!s_dualWeaponFlagsValid[clientNum][weapon])
	{
		return qfalse;
	}

	return s_dualWeaponFlags[clientNum][weapon];
}


void CG_ClearWeaponStateForClient( int clientNum )
{
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}

	memset(s_weaponOptionFlags[clientNum], 0, sizeof(s_weaponOptionFlags[clientNum]));
	memset(s_weaponOptionFlagsValid[clientNum], 0, sizeof(s_weaponOptionFlagsValid[clientNum]));
	memset(s_weaponOptionFlagsAuthoritative[clientNum], 0, sizeof(s_weaponOptionFlagsAuthoritative[clientNum]));
	memset(s_dualWeaponFlags[clientNum], 0, sizeof(s_dualWeaponFlags[clientNum]));
	memset(s_dualWeaponFlagsValid[clientNum], 0, sizeof(s_dualWeaponFlagsValid[clientNum]));
	memset(s_dualMuzzleFlashTime[clientNum], 0, sizeof(s_dualMuzzleFlashTime[clientNum]));
	memset(s_dualAltMuzzleFlashTime[clientNum], 0, sizeof(s_dualAltMuzzleFlashTime[clientNum]));
	s_dualFireSide[clientNum] = 0;
	memset(s_obpMuzzleSamples[clientNum], 0, sizeof(s_obpMuzzleSamples[clientNum]));

	CG_InvalidateHolsteredWeaponModelsForClient(clientNum);
}

qboolean CG_ShouldDisplayDualWeapon( const centity_t *cent, const playerState_t *ps, int weapon )
{
	int clientNum = -1;
	int eFlags = 0;

	if (weapon != WP_BRYAR_PISTOL && weapon != WP_BRYAR_OLD && weapon != WP_STUN_BATON)
	{
		return qfalse;
	}

	if (ps)
	{
		clientNum = ps->clientNum;
		eFlags = ps->eFlags;
	}
	else if (cent)
	{
		eFlags = cent->currentState.eFlags;
		if (cent->currentState.eType == ET_PLAYER)
		{
			clientNum = cent->currentState.number;
		}
	}

	// The serialized client state is stable across snapshot transitions.  Use it
	// whenever available so a transient zero eFlags snapshot cannot remove one
	// hand and force a needless Ghoul2 recopy.
	if (clientNum >= 0 && clientNum < MAX_CLIENTS && s_dualWeaponFlagsValid[clientNum][weapon])
	{
		return s_dualWeaponFlags[clientNum][weapon];
	}

	return (eFlags & EF_DUAL_WEAPONS) ? qtrue : qfalse;
}


static int CG_SkillLevelFromForceInfo( const char *forceInfo, int skill )
{
	int index;
	char levelChar;

	if (!forceInfo || skill < 0 || skill >= NUM_SKILLS)
	{
		return FORCE_LEVEL_0;
	}

	index = NUM_FORCE_POWERS + skill + 4;
	if (index < 0 || index >= (int)strlen(forceInfo))
	{
		return FORCE_LEVEL_0;
	}

	levelChar = forceInfo[index];
	if (levelChar < '0' || levelChar > '3')
	{
		return FORCE_LEVEL_0;
	}

	return levelChar - '0';
}

static qboolean CG_WeaponSkillIndices( int weapon, int *baseSkill, int *optionASkill, int *optionBSkill )
{
	if (!baseSkill || !optionASkill || !optionBSkill)
	{
		return qfalse;
	}

	switch (weapon)
	{
	case WP_BRYAR_PISTOL:
		*baseSkill = SK_PISTOL;
		*optionASkill = SK_PISTOLA;
		*optionBSkill = SK_PISTOLB;
		return qtrue;
	case WP_BLASTER:
		*baseSkill = SK_BLASTER;
		*optionASkill = SK_BLASTERA;
		*optionBSkill = SK_BLASTERB;
		return qtrue;
	case WP_DISRUPTOR:
		*baseSkill = SK_DISRUPTOR;
		*optionASkill = SK_DISRUPTORA;
		*optionBSkill = SK_DISRUPTORB;
		return qtrue;
	case WP_BOWCASTER:
		*baseSkill = SK_BOWCASTER;
		*optionASkill = SK_BOWCASTERA;
		*optionBSkill = SK_BOWCASTERB;
		return qtrue;
	case WP_REPEATER:
		*baseSkill = SK_REPEATER;
		*optionASkill = SK_REPEATERA;
		*optionBSkill = SK_REPEATERB;
		return qtrue;
	case WP_DEMP2:
		*baseSkill = SK_DEMP2;
		*optionASkill = SK_DEMP2A;
		*optionBSkill = SK_DEMP2B;
		return qtrue;
	case WP_FLECHETTE:
		*baseSkill = SK_FLECHETTE;
		*optionASkill = SK_FLECHETTEA;
		*optionBSkill = SK_FLECHETTEB;
		return qtrue;
	case WP_CONCUSSION:
		*baseSkill = SK_CONCUSSION;
		*optionASkill = SK_CONCUSSIONA;
		*optionBSkill = SK_CONCUSSIONB;
		return qtrue;
	case WP_ROCKET_LAUNCHER:
		*baseSkill = SK_ROCKET;
		*optionASkill = SK_ROCKETA;
		*optionBSkill = SK_ROCKETB;
		return qtrue;
	case WP_THERMAL:
		*baseSkill = SK_THERMAL;
		*optionASkill = SK_THERMALA;
		*optionBSkill = SK_THERMALB;
		return qtrue;
	case WP_TRIP_MINE:
		*baseSkill = SK_TRIPMINE;
		*optionASkill = SK_TRIPMINEA;
		*optionBSkill = SK_TRIPMINEB;
		return qtrue;
	case WP_DET_PACK:
		*baseSkill = SK_DETPACK;
		*optionASkill = SK_DETPACKA;
		*optionBSkill = SK_DETPACKB;
		return qtrue;
	case WP_BRYAR_OLD:
		*baseSkill = SK_OLD;
		*optionASkill = SK_OLDA;
		*optionBSkill = SK_OLDB;
		return qtrue;
	default:
		return qfalse;
	}
}

static qboolean CG_WeaponOptionFlagsFromClientInfoDirect( const clientInfo_t *ci, int weapon, int *optionFlags )
{
	int baseSkill, optionASkill, optionBSkill;
	int baseLevel, optionALevel, optionBLevel;

	if (optionFlags)
	{
		*optionFlags = 0;
	}

	if (!ci || !ci->infoValid || !optionFlags || weapon <= WP_NONE || weapon >= MAX_WEAPONS)
	{
		return qfalse;
	}

	if (!CG_WeaponSkillIndices(weapon, &baseSkill, &optionASkill, &optionBSkill))
	{
		return qfalse;
	}

	baseLevel = CG_SkillLevelFromForceInfo(ci->forcePowers, baseSkill);
	if (baseLevel < FORCE_LEVEL_1)
	{
		return qfalse;
	}

	optionALevel = CG_SkillLevelFromForceInfo(ci->forcePowers, optionASkill);
	optionBLevel = CG_SkillLevelFromForceInfo(ci->forcePowers, optionBSkill);

	// Mirror the QAGAME/bg_pmove weapon option priority exactly:
	// A level 2, A level 3, B level 1, B level 2, B level 3.
	if (optionALevel == FORCE_LEVEL_2)
	{
		*optionFlags = EF2_WP_OPTION_2;
	}
	else if (optionALevel == FORCE_LEVEL_3)
	{
		*optionFlags = EF2_WP_OPTION_3;
	}
	else if (optionBLevel == FORCE_LEVEL_1)
	{
		*optionFlags = EF2_WP_OPTION_4;
	}
	else if (optionBLevel == FORCE_LEVEL_2)
	{
		*optionFlags = EF2_WP_OPTION_5;
	}
	else if (optionBLevel == FORCE_LEVEL_3)
	{
		*optionFlags = EF2_WP_OPTION_6;
	}
	else
	{
		*optionFlags = 0;
	}

	// qtrue means the weapon/skill data was valid.  A zero flag is a valid base variant.
	return qtrue;
}

static qboolean CG_WeaponOptionFlagsFromClientInfo( const centity_t *cent, int weapon, int *optionFlags )
{
	clientInfo_t *ci = NULL;

	if (!cent || weapon <= WP_NONE || weapon >= MAX_WEAPONS)
	{
		if (optionFlags)
		{
			*optionFlags = 0;
		}
		return qfalse;
	}

	if (cent->currentState.eType == ET_NPC)
	{
		ci = cent->npcClient;
	}
	else if (cent->currentState.number >= 0 && cent->currentState.number < MAX_CLIENTS)
	{
		ci = &cgs.clientinfo[cent->currentState.number];
	}

	return CG_WeaponOptionFlagsFromClientInfoDirect(ci, weapon, optionFlags);
}

static int CG_RememberedWeaponOptionFlags( const centity_t *cent, int weapon )
{
	int entNum;
	int liveFlags = 0;
	int skillFlags = 0;

	if (!cent || weapon <= WP_NONE || weapon >= MAX_WEAPONS)
	{
		return 0;
	}

	entNum = cent->currentState.number;
	if (entNum < 0 || entNum >= MAX_GENTITIES)
	{
		return 0;
	}

	/*
	 * Preserve original OBP third-person behaviour: the replicated state of the
	 * weapon that is actually in the player's hands is the primary source for
	 * its model variant.  This is especially important after spawn and during
	 * profile restoration, when the per-client configstring can briefly contain
	 * base ('0') entries even though playerState/entityState already carries the
	 * correct EF2_WP_OPTION_* bit.
	 *
	 * Only accept a non-zero live value immediately.  A transient zero can occur
	 * between weapon-switch snapshots, so a known non-zero server/clientinfo
	 * value is allowed to bridge that one-frame gap below.
	 */
	if (cent->currentState.weapon == weapon)
	{
		liveFlags = (cent->currentState.eFlags2 & CG_WEAPON_OPTION_FLAG_MASK);
		if (liveFlags != 0)
		{
			if (!s_weaponOptionFlagsValid[entNum][weapon] ||
				s_weaponOptionFlags[entNum][weapon] != liveFlags ||
				s_weaponOptionFlagsAuthoritative[entNum][weapon])
			{
				s_weaponOptionFlags[entNum][weapon] = liveFlags;
				s_weaponOptionFlagsValid[entNum][weapon] = qtrue;
				s_weaponOptionFlagsAuthoritative[entNum][weapon] = qfalse;
				CG_InvalidateHolsteredWeaponModelsForClient(entNum);
			}
			return liveFlags;
		}
	}

	/*
	 * The compact per-weapon wpf configstring is the authoritative source for
	 * inactive/holstered weapons and the bridge for a transient zero snapshot.
	 * Check it before the legacy clientInfo force-profile fallback: the extended
	 * OBP skill profile is longer than the original JA forcepowers string and is
	 * not guaranteed to be present in clientInfo at full length.  Letting that
	 * fallback overwrite wpf was another route back to the base model.
	 */
	if (s_weaponOptionFlagsValid[entNum][weapon] &&
		s_weaponOptionFlagsAuthoritative[entNum][weapon])
	{
		return s_weaponOptionFlags[entNum][weapon];
	}

	/* Skill-derived clientinfo is only a fallback when no authoritative wpf value exists. */
	if (CG_WeaponOptionFlagsFromClientInfo(cent, weapon, &skillFlags))
	{
		if (!s_weaponOptionFlagsValid[entNum][weapon] ||
			s_weaponOptionFlags[entNum][weapon] != skillFlags)
		{
			s_weaponOptionFlags[entNum][weapon] = skillFlags;
			s_weaponOptionFlagsValid[entNum][weapon] = qtrue;
			s_weaponOptionFlagsAuthoritative[entNum][weapon] = qfalse;
			CG_InvalidateHolsteredWeaponModelsForClient(entNum);
		}
		return skillFlags;
	}

	if (cent->currentState.weapon == weapon)
	{
		if (!s_weaponOptionFlagsValid[entNum][weapon] ||
			s_weaponOptionFlags[entNum][weapon] != 0)
		{
			s_weaponOptionFlags[entNum][weapon] = 0;
			s_weaponOptionFlagsValid[entNum][weapon] = qtrue;
			s_weaponOptionFlagsAuthoritative[entNum][weapon] = qfalse;
			CG_InvalidateHolsteredWeaponModelsForClient(entNum);
		}
		return 0;
	}

	if (s_weaponOptionFlagsValid[entNum][weapon])
	{
		return s_weaponOptionFlags[entNum][weapon];
	}

	return 0;
}

static void CG_InitWeaponOptionFlagsForClientNum( int clientNum )
{
	int weapon;
	qboolean changed = qfalse;
	clientInfo_t *ci;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}

	ci = &cgs.clientinfo[clientNum];
	if (!ci->infoValid)
	{
		return;
	}

	for (weapon = WP_NONE + 1; weapon < MAX_WEAPONS; weapon++)
	{
		int skillFlags = 0;

		/* Never replace a compact serialized wpf value with the legacy force-profile fallback. */
		if (s_weaponOptionFlagsValid[clientNum][weapon] &&
			s_weaponOptionFlagsAuthoritative[clientNum][weapon])
		{
			continue;
		}

		if (!CG_WeaponOptionFlagsFromClientInfoDirect(ci, weapon, &skillFlags))
		{
			continue;
		}

		// A zero/base variant is still a valid fallback variant.
		if (!s_weaponOptionFlagsValid[clientNum][weapon] ||
			s_weaponOptionFlags[clientNum][weapon] != skillFlags)
		{
			s_weaponOptionFlags[clientNum][weapon] = skillFlags;
			s_weaponOptionFlagsValid[clientNum][weapon] = qtrue;
			s_weaponOptionFlagsAuthoritative[clientNum][weapon] = qfalse;
			changed = qtrue;
		}
	}

	if (changed)
	{
		CG_InvalidateHolsteredWeaponModelsForClient(clientNum);
	}
}

void CG_InitWeaponOptionFlagsForClient( centity_t *cent )
{
	int entNum;

	if (!cent)
	{
		return;
	}

	// Prefer pointer position over currentState.number for early clientinfo loads.
	// currentState.number may still be unset/stale when CG_NewClientInfo() seeds
	// model flags at spawn, which made holsters cache wrong models until hover.
	if (cent >= cg_entities && cent < cg_entities + MAX_CLIENTS)
	{
		CG_InitWeaponOptionFlagsForClientNum((int)(cent - cg_entities));
		return;
	}

	entNum = cent->currentState.number;
	if (entNum >= 0 && entNum < MAX_CLIENTS)
	{
		CG_InitWeaponOptionFlagsForClientNum(entNum);
	}
}

static int CG_GetWeaponOptionIndex( int eFlags2 )
{
	if (eFlags2 & EF2_WP_OPTION_6)
	{
		return 6;
	}
	if (eFlags2 & EF2_WP_OPTION_5)
	{
		return 5;
	}
	if (eFlags2 & EF2_WP_OPTION_4)
	{
		return 4;
	}
	if (eFlags2 & EF2_WP_OPTION_3)
	{
		return 3;
	}
	if (eFlags2 & EF2_WP_OPTION_2)
	{
		return 2;
	}

	return 1;
}

static qboolean CG_DualAltFiresBoth( const centity_t *cent )
{
	const entityState_t *ent = &cent->currentState;
	const int opt = CG_GetWeaponOptionIndex( ent->eFlags2 );

	/*
	Keep cgame synchronized with the actual QAGAME firing functions and the
	charging rules in bg_pmove.c:

	WP_BRYAR_PISTOL
	  1 (base) and 6 are charged alternate fire and discharge both pistols.
	  2 and 5 are three-round burst; 3 and 4 are fully automatic.
	  All four non-charged variants alternate hands per round.

	WP_BRYAR_OLD
	  1 (base) is charged and discharges both pistols.
	  2 and 4 are three-round burst; 3, 5 and 6 are fully automatic.
	  All non-charged variants alternate hands per round.
	*/
	if ( ent->weapon == WP_BRYAR_PISTOL )
	{
		return (opt == 1 || opt == 6) ? qtrue : qfalse;
	}

	if ( ent->weapon == WP_BRYAR_OLD )
	{
		return (opt == 1) ? qtrue : qfalse;
	}

	// WP_STUN_BATON alternates; it never forces both hands for one event.
	return qfalse;
}

static qboolean CG_UsesTrackedDualMuzzleFlash( const centity_t *cent )
{
	if ( !cent || !(cent->currentState.eFlags & EF_DUAL_WEAPONS) )
	{
		return qfalse;
	}

	return (cent->currentState.weapon == WP_BRYAR_PISTOL ||
		cent->currentState.weapon == WP_BRYAR_OLD ||
		cent->currentState.weapon == WP_STUN_BATON) ? qtrue : qfalse;
}

static qboolean CG_DualMuzzleFlashActive( const centity_t *cent, qboolean leftHand )
{
	const int entnum = cent ? cent->currentState.number : -1;
	const int side = leftHand ? 1 : 0;
	int flashTime;

	if ( entnum < 0 || entnum >= MAX_GENTITIES )
	{
		return qfalse;
	}

	flashTime = s_dualMuzzleFlashTime[entnum][side];
	if ( flashTime <= 0 || cg.time < flashTime )
	{
		return qfalse;
	}

	return (cg.time - flashTime <= MUZZLE_FLASH_TIME) ? qtrue : qfalse;
}

/* The supplied blaster/pistol muzzle visuals last 50 ms by default (bowcaster
 * sprites 30 ms, repeater sprites 30 ms), and their embedded lights/sounds are
 * one-shot effects.  Replaying the whole effect on each frame of the 20 ms
 * muzzle window creates several overlapping copies at high rendering rates.
 * In a mass battle, emit those remote impulse effects once per firing hand.
 * Keep view/local feedback and non-impulse weapons on their existing path.
 * Stamping only after a real submission allows a culled/missing-model first
 * frame to retry while its flash window is still active. */
static void CG_OBP_PlayMuzzleEffect( centity_t *cent, fxHandle_t effect,
    vec3_t origin, vec3_t axis[3], qboolean thirdPerson, qboolean leftHand )
{
    const int side = leftHand ? 1 : 0;
    int flashTime;
    qboolean oncePerShot = qfalse;

    if (!cent || !effect)
        return;

    flashTime = cent->muzzleFlashTime;
    if (CG_UsesTrackedDualMuzzleFlash(cent) &&
        cent->currentState.number >= 0 && cent->currentState.number < MAX_GENTITIES)
        flashTime = s_dualMuzzleFlashTime[cent->currentState.number][side];

    switch (cent->currentState.weapon)
    {
    case WP_BRYAR_PISTOL: case WP_BRYAR_OLD: case WP_BLASTER:
    case WP_BOWCASTER: case WP_REPEATER: case WP_DISRUPTOR:
    case WP_CONCUSSION: case WP_FLECHETTE: case WP_ROCKET_LAUNCHER:
        oncePerShot = qtrue;
        break;
    default:
        break;
    }

    if (oncePerShot && cent->muzzleEffectTime[side] == flashTime)
        return;

    if (!thirdPerson)
        trap_FX_PlayEntityEffectID(effect, origin, axis, -1, -1, -1, -1);
    else
        trap_FX_PlayEffectID(effect, origin, axis[0], -1, -1);

    cent->muzzleEffectTime[side] = flashTime;
}

/*
=============================
CG_GetUnifiedMuzzleEffect

Primary and alternate fire deliberately share the same muzzle visual.  Use the
registered alt-muzzle handle as the single source of truth for every weapon
option so the two firing modes cannot drift apart again.
=============================
*/
static fxHandle_t CG_GetUnifiedMuzzleEffect( const weaponInfo_t *weapon, int eFlags2, qboolean altFire )
{
	fxHandle_t effect = 0;
	if ( !weapon ) return 0;
	if ( altFire )
	{
		if ( eFlags2 & EF2_WP_OPTION_6 ) effect = weapon->altMuzzle6Effect;
		else if ( eFlags2 & EF2_WP_OPTION_5 ) effect = weapon->altMuzzle5Effect;
		else if ( eFlags2 & EF2_WP_OPTION_4 ) effect = weapon->altMuzzle4Effect;
		else if ( eFlags2 & EF2_WP_OPTION_3 ) effect = weapon->altMuzzle3Effect;
		else if ( eFlags2 & EF2_WP_OPTION_2 ) effect = weapon->altMuzzle2Effect;
		else effect = weapon->altMuzzleEffect;
	}
	else
	{
		if ( eFlags2 & EF2_WP_OPTION_6 ) effect = weapon->muzzle6Effect;
		else if ( eFlags2 & EF2_WP_OPTION_5 ) effect = weapon->muzzle5Effect;
		else if ( eFlags2 & EF2_WP_OPTION_4 ) effect = weapon->muzzle4Effect;
		else if ( eFlags2 & EF2_WP_OPTION_3 ) effect = weapon->muzzle3Effect;
		else if ( eFlags2 & EF2_WP_OPTION_2 ) effect = weapon->muzzle2Effect;
		else effect = weapon->muzzleEffect;
	}
	return effect;
}

/*
=============================
CG_BuildMuzzleEffectAxis

Weapon assets use several different local tag/bolt axis conventions.  Keep the
authored tag/bolt ORIGIN, but orient the purely cosmetic muzzle effect from the
actual firing aim.  This prevents a valid model with a rotated tag axis from
launching a long muzzle effect sideways/upwards while leaving projectile
origins, trajectories, Ghoul2 attachments and network state untouched.
=============================
*/
static void CG_BuildMuzzleEffectAxis( const playerState_t *ps, const centity_t *cent, vec3_t axis[3] )
{
	vec3_t aimAngles;

	if ( ps )
	{
		VectorCopy( ps->viewangles, aimAngles );
	}
	else if ( cent )
	{
		/* BG_PlayerStateToEntityState serializes viewangles into apos.trBase. */
		VectorCopy( cent->currentState.apos.trBase, aimAngles );
	}
	else
	{
		VectorClear( aimAngles );
	}

	AnglesToAxis( aimAngles, axis );
}

static int CG_DualViewWeaponRecoilFrame( const playerState_t *ps, const centity_t *cent, qboolean leftHand )
{
	// Only used as a fallback when the torso anim doesn't map to weapon frames.
	// Keep it tight and predictable: 6-frame bump over ~60ms after the firing event.
	const int entnum = cent->currentState.number;
	const int side = leftHand ? 1 : 0;
	const int t = s_dualMuzzleFlashTime[entnum][side];
	if ( t <= 0 )
	{
		return 0;
	}
	// Guard against time going backwards (demo rewind etc)
	if ( cg.time < t )
	{
		return 0;
	}
	{
		int dt = cg.time - t;
		if ( dt >= 0 && dt < 60 )
		{
			int f = 1 + (dt / 10);
			if ( f > 6 )
			{
				f = 6;
			}
			return f;
		}
	}
	return 0;
}
extern vec4_t	redhudtint;
extern float	*hudTintColor;

/*
Ghoul2 Insert Start
*/
// set up the appropriate ghoul2 info to a refent
void CG_SetGhoul2InfoRef( refEntity_t *ent, refEntity_t	*s1)
{
	ent->ghoul2 = s1->ghoul2;
	VectorCopy( s1->modelScale, ent->modelScale);
	ent->radius = s1->radius;
	VectorCopy( s1->angles, ent->angles);
}

/*
Ghoul2 Insert End
*/
char *showWeaponsName[] = 
{
	"NONE2",//WP_NONE
	"STUN_BATON2",//WP_STUN_BATON
	"MELEE2",//WP_MELEE
	"SABER2",//WP_SABER
	"BRYAR_PISTOL2",//WP_BRYAR_PISTOL
	"BLASTER2",//WP_BLASTER
	"DISRUPTOR2",//WP_DISRUPTOR
	"BOWCASTER2",//WP_BOWCASTER
	"REPEATER2",//WP_REPEATER
	"DEMP22",//WP_DEMP2
	"FLECHETTE2",//WP_FLECHETTE
	"ROCKET_LAUNCHER2",//WP_ROCKET_LAUNCHER
	"THERMAL2",//WP_THERMAL
	"TRIP_MINE2",//WP_TRIP_MINE
	"DET_PACK2",//WP_DET_PACK
	"CONCUSSION2",//WP_CONCUSSION
	"BRYAR_OLD2",//WP_BRYAR_OLD
	"EMPLACED_GUN2",//WP_EMPLACED_GUN
	"TURRET2",//WT_TURRET
	NULL
};

char *showWeaponsName2[] = 
{
	"NONE3",//WP_NONE
	"STUN_BATON3",//WP_STUN_BATON
	"MELEE3",//WP_MELEE
	"SABER3",//WP_SABER
	"BRYAR_PISTOL3",//WP_BRYAR_PISTOL
	"BLASTER3",//WP_BLASTER
	"DISRUPTOR3",//WP_DISRUPTOR
	"BOWCASTER3",//WP_BOWCASTER
	"REPEATER3",//WP_REPEATER
	"DEMP23",//WP_DEMP2
	"FLECHETTE3",//WP_FLECHETTE
	"ROCKET_LAUNCHER3",//WP_ROCKET_LAUNCHER
	"THERMAL3",//WP_THERMAL
	"TRIP_MINE3",//WP_TRIP_MINE
	"DET_PACK3",//WP_DET_PACK
	"CONCUSSION3",//WP_CONCUSSION
	"BRYAR_OLD3",//WP_BRYAR_OLD
	"EMPLACED_GUN3",//WP_EMPLACED_GUN
	"TURRET3",//WT_TURRET
	NULL
};

char *showWeaponsName3[] = 
{
	"NONE4",//WP_NONE
	"STUN_BATON4",//WP_STUN_BATON
	"MELEE4",//WP_MELEE
	"SABER4",//WP_SABER
	"BRYAR_PISTOL4",//WP_BRYAR_PISTOL
	"BLASTER4",//WP_BLASTER
	"DISRUPTOR4",//WP_DISRUPTOR
	"BOWCASTER4",//WP_BOWCASTER
	"REPEATER4",//WP_REPEATER
	"DEMP24",//WP_DEMP2
	"FLECHETTE4",//WP_FLECHETTE
	"ROCKET_LAUNCHER4",//WP_ROCKET_LAUNCHER
	"THERMAL4",//WP_THERMAL
	"TRIP_MINE4",//WP_TRIP_MINE
	"DET_PACK4",//WP_DET_PACK
	"CONCUSSION4",//WP_CONCUSSION
	"BRYAR_OLD4",//WP_BRYAR_OLD
	"EMPLACED_GUN4",//WP_EMPLACED_GUN
	"TURRET4",//WT_TURRET
	NULL
};

char *showWeaponsName4[] = 
{
	"NONE5",//WP_NONE
	"STUN_BATON5",//WP_STUN_BATON
	"MELEE5",//WP_MELEE
	"SABER5",//WP_SABER
	"BRYAR_PISTOL5",//WP_BRYAR_PISTOL
	"BLASTER5",//WP_BLASTER
	"DISRUPTOR5",//WP_DISRUPTOR
	"BOWCASTER5",//WP_BOWCASTER
	"REPEATER5",//WP_REPEATER
	"DEMP25",//WP_DEMP2
	"FLECHETTE5",//WP_FLECHETTE
	"ROCKET_LAUNCHER5",//WP_ROCKET_LAUNCHER
	"THERMAL5",//WP_THERMAL
	"TRIP_MINE5",//WP_TRIP_MINE
	"DET_PACK5",//WP_DET_PACK
	"CONCUSSION5",//WP_CONCUSSION
	"BRYAR_OLD5",//WP_BRYAR_OLD
	"EMPLACED_GUN5",//WP_EMPLACED_GUN
	"TURRET5",//WT_TURRET
	NULL
};

char *showWeaponsName5[] = 
{
	"NONE6",//WP_NONE
	"STUN_BATON6",//WP_STUN_BATON
	"MELEE6",//WP_MELEE
	"SABER6",//WP_SABER
	"BRYAR_PISTOL6",//WP_BRYAR_PISTOL
	"BLASTER6",//WP_BLASTER
	"DISRUPTOR6",//WP_DISRUPTOR
	"BOWCASTER6",//WP_BOWCASTER
	"REPEATER6",//WP_REPEATER
	"DEMP26",//WP_DEMP2
	"FLECHETTE6",//WP_FLECHETTE
	"ROCKET_LAUNCHER6",//WP_ROCKET_LAUNCHER
	"THERMAL6",//WP_THERMAL
	"TRIP_MINE6",//WP_TRIP_MINE
	"DET_PACK6",//WP_DET_PACK
	"CONCUSSION6",//WP_CONCUSSION
	"BRYAR_OLD6",//WP_BRYAR_OLD
	"EMPLACED_GUN6",//WP_EMPLACED_GUN
	"TURRET6",//WT_TURRET
	NULL
};

char *showWeaponsName6[] = 
{
	"NONE7",//WP_NONE
	"STUN_BATON7",//WP_STUN_BATON
	"MELEE7",//WP_MELEE
	"SABER7",//WP_SABER
	"BRYAR_PISTOL7",//WP_BRYAR_PISTOL
	"BLASTER7",//WP_BLASTER
	"DISRUPTOR7",//WP_DISRUPTOR
	"BOWCASTER7",//WP_BOWCASTER
	"REPEATER7",//WP_REPEATER
	"DEMP27",//WP_DEMP2
	"FLECHETTE7",//WP_FLECHETTE
	"ROCKET_LAUNCHER7",//WP_ROCKET_LAUNCHER
	"THERMAL7",//WP_THERMAL
	"TRIP_MINE7",//WP_TRIP_MINE
	"DET_PACK7",//WP_DET_PACK
	"CONCUSSION7",//WP_CONCUSSION
	"BRYAR_OLD7",//WP_BRYAR_OLD
	"EMPLACED_GUN7",//WP_EMPLACED_GUN
	"TURRET7",//WT_TURRET
	NULL
};

/*
=================
CG_RegisterItemVisuals

The server says this item is used on this level
=================
*/
void CG_RegisterItemVisuals( int itemNum ) {
	itemInfo_t		*itemInfo;
	gitem_t			*item;
	int				handle;

	if ( itemNum < 0 || itemNum >= bg_numItems ) {
		CG_Error( "CG_RegisterItemVisuals: itemNum %d out of range [0-%d]", itemNum, bg_numItems-1 );
	}

	itemInfo = &cg_items[ itemNum ];
	if ( itemInfo->registered ) {
		return;
	}

	item = &bg_itemlist[ itemNum ];

	memset( itemInfo, 0, sizeof( *itemInfo ) );
	itemInfo->registered = qtrue;

	if (item->giType == IT_TEAM &&
		(item->giTag == PW_REDFLAG || item->giTag == PW_BLUEFLAG) &&
		cgs.gametype == GT_CTY)
	{ //in CTY the flag model is different
		itemInfo->models[0] = trap_R_RegisterModel( item->world_model[1] );
	}
	else if (item->giType == IT_WEAPON &&
		(item->giTag == WP_THERMAL || item->giTag == WP_TRIP_MINE || item->giTag == WP_DET_PACK))
	{
		itemInfo->models[0] = trap_R_RegisterModel( item->world_model[1] );
	}
	else
	{
		itemInfo->models[0] = trap_R_RegisterModel( item->world_model[0] );
	}
/*
Ghoul2 Insert Start
*/
	if (!Q_stricmp(&item->world_model[0][strlen(item->world_model[0]) - 4], ".glm"))
	{
		handle = trap_G2API_InitGhoul2Model(&itemInfo->g2Models[0], item->world_model[0], 0 , 0, 0, 0, 0);
		if (handle<0)
		{
			itemInfo->g2Models[0] = NULL;
		}
		else
		{
			itemInfo->radius[0] = 60;
		}
	}
/*
Ghoul2 Insert End
*/
	if (item->icon)
	{
		if (item->giType == IT_HEALTH)
		{ //medpack gets nomip'd by the ui or something I guess.
			itemInfo->icon = trap_R_RegisterShaderNoMip( item->icon );
		}
		else
		{
			itemInfo->icon = trap_R_RegisterShader( item->icon );
		}
	}
	else
	{
		itemInfo->icon = 0;
	}

	if ( item->giType == IT_WEAPON ) {
		CG_RegisterWeapon( item->giTag );
	}

	//
	// powerups have an accompanying ring or sphere
	//
	if ( item->giType == IT_POWERUP || item->giType == IT_HEALTH || 
		item->giType == IT_ARMOR || item->giType == IT_HOLDABLE ) {
		if ( item->world_model[1] ) {
			itemInfo->models[1] = trap_R_RegisterModel( item->world_model[1] );
		}
	}
}


/*
========================================================================================

VIEW WEAPON

========================================================================================
*/

#define WEAPON_FORCE_BUSY_HOLSTER

#ifdef WEAPON_FORCE_BUSY_HOLSTER
//rww - this was done as a last resort. Forgive me.
static int cgWeapFrame = 0;
static int cgWeapFrameTime = 0;

void CG_ResetWeaponEffects(void)
{
    int i;
    for (i = 0; i < MAX_GENTITIES; ++i)
        cg_entities[i].muzzleEffectTime[0] = cg_entities[i].muzzleEffectTime[1] = -1;
    memset(s_dualMuzzleFlashTime, 0, sizeof(s_dualMuzzleFlashTime));
    memset(s_dualAltMuzzleFlashTime, 0, sizeof(s_dualAltMuzzleFlashTime));
    memset(s_dualFireSide, 0, sizeof(s_dualFireSide));
	memset(s_obpMuzzleSamples, 0, sizeof(s_obpMuzzleSamples));
    s_obpGunfireFrameTime = -1;
    s_obpGunfireEventsThisFrame = 0;
    cgWeapFrame = cgWeapFrameTime = 0;
}
#endif

/*
=================
CG_MapTorsoToWeaponFrame

=================
*/
static int CG_MapTorsoToWeaponFrame( clientInfo_t *ci, int frame, int animNum ) {
	animation_t *animations = bgHumanoidAnimations;
#ifdef WEAPON_FORCE_BUSY_HOLSTER
	if (cg.snap->ps.forceHandExtend != HANDEXTEND_NONE || cgWeapFrameTime > cg.time)
	{ //the reason for the after delay is so that it doesn't snap the weapon frame to the "idle" (0) frame
		//for a very quick moment
		if (cgWeapFrame < 6)
		{
			cgWeapFrame = 6;
			cgWeapFrameTime = cg.time + 10;
		}

		if (cgWeapFrameTime < cg.time && cgWeapFrame < 10)
		{
			cgWeapFrame++;
			cgWeapFrameTime = cg.time + 10;
		}

		if (cg.snap->ps.forceHandExtend != HANDEXTEND_NONE &&
			cgWeapFrame == 10)
		{
			cgWeapFrameTime = cg.time + 100;
		}

		return cgWeapFrame;
	}
	else
	{
		cgWeapFrame = 0;
		cgWeapFrameTime = 0;
	}
#endif

	switch( animNum )
	{
	case TORSO_DROPWEAP1:
		if ( frame >= animations[animNum].firstFrame && frame < animations[animNum].firstFrame + 5 ) 
		{
			return frame - animations[animNum].firstFrame + 6;
		}
		break;

	case TORSO_RAISEWEAP1:
		if ( frame >= animations[animNum].firstFrame && frame < animations[animNum].firstFrame + 4 ) 
		{
			return frame - animations[animNum].firstFrame + 6 + 4;
		}
		break;
	case BOTH_ATTACK1:
	case BOTH_ATTACK2:
	case BOTH_ATTACK3:
	case BOTH_ATTACK4:
	case BOTH_ATTACK10:
	case BOTH_THERMAL_THROW:
		if ( frame >= animations[animNum].firstFrame && frame < animations[animNum].firstFrame + 6 ) 
		{
			return 1 + ( frame - animations[animNum].firstFrame );
		}

		break;
	}	
	return -1;
}


/*
==============
CG_CalculateWeaponPosition
==============
*/
static void CG_CalculateWeaponPosition( vec3_t origin, vec3_t angles ) {
	float	scale;
	int		delta;
	float	fracsin;

	VectorCopy( cg.refdef.vieworg, origin );
	VectorCopy( cg.refdef.viewangles, angles );

	// on odd legs, invert some angles
	if ( cg.bobcycle & 1 ) {
		scale = -cg.xyspeed;
	} else {
		scale = cg.xyspeed;
	}

	// gun angles from bobbing
	angles[ROLL] += scale * cg.bobfracsin * 0.005;
	angles[YAW] += scale * cg.bobfracsin * 0.01;
	angles[PITCH] += cg.xyspeed * cg.bobfracsin * 0.005;

	// drop the weapon when landing
	delta = cg.time - cg.landTime;
	if ( delta < LAND_DEFLECT_TIME ) {
		origin[2] += cg.landChange*0.25 * delta / LAND_DEFLECT_TIME;
	} else if ( delta < LAND_DEFLECT_TIME + LAND_RETURN_TIME ) {
		origin[2] += cg.landChange*0.25 * 
			(LAND_DEFLECT_TIME + LAND_RETURN_TIME - delta) / LAND_RETURN_TIME;
	}

#if 0
	// drop the weapon when stair climbing
	delta = cg.time - cg.stepTime;
	if ( delta < STEP_TIME/2 ) {
		origin[2] -= cg.stepChange*0.25 * delta / (STEP_TIME/2);
	} else if ( delta < STEP_TIME ) {
		origin[2] -= cg.stepChange*0.25 * (STEP_TIME - delta) / (STEP_TIME/2);
	}
#endif

	// idle drift
	scale = cg.xyspeed + 40;
	fracsin = sin( cg.time * 0.001 );
	angles[ROLL] += scale * fracsin * 0.01;
	angles[YAW] += scale * fracsin * 0.01;
	angles[PITCH] += scale * fracsin * 0.01;
}


/*
===============
CG_LightningBolt

Origin will be the exact tag point, which is slightly
different than the muzzle point used for determining hits.
The cent should be the non-predicted cent if it is from the player,
so the endpoint will reflect the simulated strike (lagging the predicted
angle)
===============
*/
static void CG_LightningBolt( centity_t *cent, vec3_t origin ) {
//	trace_t  trace;
	refEntity_t  beam;
//	vec3_t   forward;
//	vec3_t   muzzlePoint, endPoint;

	//Must be a durational weapon that continuously generates an effect.
	if ( cent->currentState.weapon == WP_DEMP2 && cent->currentState.eFlags & EF_ALT_FIRING ) 
	{ /*nothing*/ }
	else
	{
		return;
	}

	memset( &beam, 0, sizeof( beam ) );

	// NOTENOTE No lightning gun-ish stuff yet.
/*
	// CPMA  "true" lightning
	if ((cent->currentState.number == cg.predictedPlayerState.clientNum) && (cg_trueLightning.value != 0)) {
		vec3_t angle;
		int i;

		for (i = 0; i < 3; i++) {
			float a = cent->lerpAngles[i] - cg.refdef.viewangles[i];
			if (a > 180) {
				a -= 360;
			}
			if (a < -180) {
				a += 360;
			}

			angle[i] = cg.refdef.viewangles[i] + a * (1.0 - cg_trueLightning.value);
			if (angle[i] < 0) {
				angle[i] += 360;
			}
			if (angle[i] > 360) {
				angle[i] -= 360;
			}
		}

		AngleVectors(angle, forward, NULL, NULL );
		VectorCopy(cent->lerpOrigin, muzzlePoint );
//		VectorCopy(cg.refdef.vieworg, muzzlePoint );
	} else {
		// !CPMA
		AngleVectors( cent->lerpAngles, forward, NULL, NULL );
		VectorCopy(cent->lerpOrigin, muzzlePoint );
	}

	// FIXME: crouch
	muzzlePoint[2] += DEFAULT_VIEWHEIGHT;

	VectorMA( muzzlePoint, 14, forward, muzzlePoint );

	// project forward by the lightning range
	VectorMA( muzzlePoint, LIGHTNING_RANGE, forward, endPoint );

	// see if it hit a wall
	CG_Trace( &trace, muzzlePoint, vec3_origin, vec3_origin, endPoint, 
		cent->currentState.number, MASK_SHOT );

	// this is the endpoint
	VectorCopy( trace.endpos, beam.oldorigin );

	// use the provided origin, even though it may be slightly
	// different than the muzzle origin
	VectorCopy( origin, beam.origin );

	beam.reType = RT_LIGHTNING;
	beam.customShader = cgs.media.lightningShader;
	trap_R_AddRefEntityToScene( &beam );
*/

	// NOTENOTE No lightning gun-ish stuff yet.
/*
	// add the impact flare if it hit something
	if ( trace.fraction < 1.0 ) {
		vec3_t	angles;
		vec3_t	dir;

		VectorSubtract( beam.oldorigin, beam.origin, dir );
		VectorNormalize( dir );

		memset( &beam, 0, sizeof( beam ) );
		beam.hModel = cgs.media.lightningExplosionModel;

		VectorMA( trace.endpos, -16, dir, beam.origin );

		// make a random orientation
		angles[0] = rand() % 360;
		angles[1] = rand() % 360;
		angles[2] = rand() % 360;
		AnglesToAxis( angles, beam.axis );
		trap_R_AddRefEntityToScene( &beam );
	}
*/
}


/*
========================
CG_AddWeaponWithPowerups
========================
*/
static void CG_AddWeaponWithPowerups( refEntity_t *gun, int powerups ) {
	// add powerup effects
	trap_R_AddRefEntityToScene( gun );

	if (cg.predictedPlayerState.electrifyTime > cg.time)
	{ //add electrocution shell
		int preShader = gun->customShader;
		if ( rand() & 1 )
		{
			gun->customShader = cgs.media.electricBodyShader;	
		}
		else
		{
			gun->customShader = cgs.media.electricBody2Shader;
		}
		trap_R_AddRefEntityToScene( gun );
		gun->customShader = preShader; //set back just to be safe
	}

}


/*
=============
CG_RegisterWeaponVariantModel

OBP R73: custom option weapons are asset-driven and some large installations can
temporarily fail a local renderer registration or contain a bad variant path.
Never turn that into an invisible first-person gun: keep the requested variant
when it registers, otherwise fall back to the already-registered base weapon.
The third-person Ghoul2 selector has the equivalent selected-or-base fallback.
=============
*/
static qhandle_t CG_RegisterWeaponVariantModel( const char *modelPath, qhandle_t fallbackModel )
{
	qhandle_t model;

	if ( !modelPath || !modelPath[0] )
	{
		return fallbackModel;
	}

	model = trap_R_RegisterModel( modelPath );
	return model ? model : fallbackModel;
}

/*
=============
CG_AddPlayerWeapon

Used for both the view weapon (ps is valid) and the world modelother character models (ps is NULL)
The main player will have this called for BOTH cases, so effects like light and
sound should only be done on the world model case.
=============
*/
void CG_AddPlayerWeapon( refEntity_t *parent, playerState_t *ps, centity_t *cent, int team, vec3_t newAngles, qboolean thirdPerson,qboolean leftweap ) {
	refEntity_t	gun;
	refEntity_t	barrel;
	vec3_t		angles;
	weapon_t	weaponNum;
	weaponInfo_t	*weapon;
	centity_t	*nonPredictedCent;
	refEntity_t	flash;

	weaponNum = cent->currentState.weapon;

	if (cent->currentState.weapon == WP_EMPLACED_GUN)
	{
		return;
	}

	if (cg.predictedPlayerState.pm_type == PM_SPECTATOR &&
		cent->currentState.number == cg.predictedPlayerState.clientNum)
	{ //spectator mode, don't draw it...
		return;
	}

	CG_RegisterWeapon( weaponNum );
	weapon = &cg_weapons[weaponNum];
/*
Ghoul2 Insert Start
*/

	memset( &gun, 0, sizeof( gun ) );

	// only do this if we are in first person, since world weapons are now handled on the server by Ghoul2
	if (!thirdPerson)
	{

		// add the weapon
		VectorCopy( parent->lightingOrigin, gun.lightingOrigin );
		gun.shadowPlane = parent->shadowPlane;
		gun.renderfx = parent->renderfx;

		if (ps)
		{	// this player, in first person view
			//gun.hModel = weapon->viewModel;
			if (cent->currentState.eFlags2 & EF2_WP_OPTION_6  )
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/SE-44C/blaster_pistol.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/f11d_blaster/blaster.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/psg/disruptor.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/STCompRifle/bowcaster.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/FWMB-10/heavy_repeater.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/CarboniteRifle/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/junglerifle/c_rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/minigun/minigun.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/Packered_MortarGun/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_THERMAL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/Stormi_TD/stormiTD.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/concussion_new/c_rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else
				{
				gun.hModel = weapon->viewModel;
				}
			
			}
			else if (cent->currentState.eFlags2 & EF2_WP_OPTION_5  )
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/Glie-44/blaster_pistol.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/EL-16/blaster.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/tusken_rifle/tusken_rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/Bowcaster_heavy/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dc-17m/dc-17m.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/CR-25_icerifle/rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/CR-1_cannon/rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/z6_rotary/rotary_cannon.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/Packered_MortarGun/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_THERMAL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/sonic_detonator/sonic_det.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/noweap/noweap.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else
				{
				gun.hModel = weapon->viewModel;
				}
			
			}
			else if (cent->currentState.eFlags2  & EF2_WP_OPTION_4  )
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/westar_if/blaster_pistol.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/sad_e5/blaster.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/proj_rifle/proj_rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/canderous_blaster/cand_blaster.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/t-21/t-21.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/CR-24_flamerifle/rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/ACP_ArrayGun/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/geonosian/sonicrifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/e60r_launcher/e60r_launcher.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_THERMAL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/V-59_Concussion/V-59_conc.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/noweap/noweap.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else
				{
				gun.hModel = weapon->viewModel;
				}
			
			}
			else if (cent->currentState.eFlags2  & EF2_WP_OPTION_3  )
			{

				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dc-17/dc-17.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dc-15s/blaster.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/clone_disruptor/clone_disruptor.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/wbowcaster/wbowcaster1.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dc-15a/dc-15a.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dc-17p/demp2.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/DoubleBarrel_ArrayGun/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/PulseCannon/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/cw_launcher/cw_launcher.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_THERMAL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/fraggrenade/thermal.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/sc-10_holdout/sc-10_holdout.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else
				{
				gun.hModel = weapon->viewModel;
				}
			
			}
			else if (cent->currentState.eFlags2  & EF2_WP_OPTION_2  )
			{

				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dh-17/dh-17_FA.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/a280/a280.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/DLT20A/dlt20a.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/ee-3/ee-3.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dlt-18_repeater/dlt-18_repeater.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/beamRIFLE/c_rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/Bryar_Rifle/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/LJ-70_ConcRifle/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/MiniMag_launcher/launcher.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_THERMAL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/plasma/plasma.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/s5_heavy_pistol/s5_pistol.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else
				{
				gun.hModel = weapon->viewModel;
				}
			
			}
			else
			{
			gun.hModel = weapon->viewModel;
			}
		}
		else
		{
			//gun.hModel = weapon->weaponModel;
			if (cent->currentState.eFlags2 & EF2_WP_OPTION_6  )
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/SE-44C/blaster_pistol.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/f11d_blaster/blaster.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/psg/disruptor.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/STCompRifle/bowcaster.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/FWMB-10/heavy_repeater.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/CarboniteRifle/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/junglerifle/c_rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/minigun/minigun.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/Packered_MortarGun/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_THERMAL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/Stormi_TD/stormiTD.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/concussion_new/c_rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else
				{
				gun.hModel = weapon->weaponModel;
				}
			
			}
			else if (cent->currentState.eFlags2 & EF2_WP_OPTION_5  )
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/Glie-44/blaster_pistol.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/EL-16/blaster.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/tusken_rifle/tusken_rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/Bowcaster_heavy/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dc-17m/dc-17m.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/CR-25_icerifle/rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/CR-1_cannon/rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/z6_rotary/rotary_cannon.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/Packered_MortarGun/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_THERMAL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/sonic_detonator/sonic_det.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/noweap/noweap.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else
				{
				gun.hModel = weapon->weaponModel;
				}
			
			}
			else if (cent->currentState.eFlags2  & EF2_WP_OPTION_4  )
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/westar_if/blaster_pistol.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/sad_e5/blaster.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/proj_rifle/proj_rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/canderous_blaster/cand_blaster.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/t-21/t-21.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/CR-24_flamerifle/rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/ACP_ArrayGun/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/geonosian/sonicrifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/e60r_launcher/e60r_launcher.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_THERMAL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/V-59_Concussion/V-59_conc.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/noweap/noweap.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else
				{
				gun.hModel = weapon->weaponModel;
				}
			
			}
			else if (cent->currentState.eFlags2  & EF2_WP_OPTION_3  )
			{

				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dc-17/dc-17.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dc-15s/blaster.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/clone_disruptor/clone_disruptor.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/wbowcaster/wbowcaster1.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dc-15a/dc-15a.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dc-17p/demp2.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/DoubleBarrel_ArrayGun/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/PulseCannon/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/cw_launcher/cw_launcher.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_THERMAL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/fraggrenade/thermal.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/sc-10_holdout/sc-10_holdout.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else
				{
				gun.hModel = weapon->weaponModel;
				}
			
			}
			else if (cent->currentState.eFlags2  & EF2_WP_OPTION_2  )
			{

				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dh-17/dh-17_FA.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/a280/a280.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/DLT20A/dlt20a.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/ee-3/ee-3.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/dlt-18_repeater/dlt-18_repeater.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/beamRIFLE/c_rifle.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/Bryar_Rifle/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons/LJ-70_ConcRifle/model.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/MiniMag_launcher/launcher.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_THERMAL)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/plasma/plasma.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				gun.hModel = CG_RegisterWeaponVariantModel("models/weapons2/s5_heavy_pistol/s5_pistol.md3", ps ? weapon->viewModel : weapon->weaponModel);
				}
				else
				{
				gun.hModel = weapon->weaponModel;
				}
			
			}
			else
			{
			gun.hModel = weapon->weaponModel;
			}
		}
		if (!gun.hModel) {
			return;
		}

		if ( !ps ) {
			// add weapon ready sound
			cent->pe.lightningFiring = qfalse;
			if ( ( cent->currentState.eFlags & EF_FIRING ) && weapon->firingSound ) {
				// lightning gun and guantlet make a different sound when fire is held down
				trap_S_AddLoopingSound( cent->currentState.number, cent->lerpOrigin, vec3_origin, weapon->firingSound );
				cent->pe.lightningFiring = qtrue;
			} else if ( weapon->readySound ) {
				trap_S_AddLoopingSound( cent->currentState.number, cent->lerpOrigin, vec3_origin, weapon->readySound );
			}
		}

		//gun.angles[1]=20;
		//gun.origin[1]=20;
		//gun.axis[1][1]=20;
		//gun.axis[0][1]=20;
		//gun.axis[2][1]=20;
		CG_PositionEntityOnTag( &gun, parent, parent->hModel, "tag_weapon");

		if (!CG_IsMindTricked(cent->currentState.trickedentindex, cg.snap->ps.clientNum))
		{
			CG_AddWeaponWithPowerups( &gun, cent->currentState.powerups ); //don't draw the weapon if the player is invisible
			/*
			if ( weaponNum == WP_STUN_BATON )
			{
				gun.shaderRGBA[0] = gun.shaderRGBA[1] = gun.shaderRGBA[2] = 25;
	
				gun.customShader = trap_R_RegisterShader( "gfx/effects/stunPass" );
				gun.renderfx = RF_RGB_TINT | RF_FIRST_PERSON | RF_DEPTHHACK;
				trap_R_AddRefEntityToScene( &gun );
			}
			*/
		}

		if (weaponNum == WP_STUN_BATON)
		{
			int i = 0;

			while (i < 3)
			{
				memset( &barrel, 0, sizeof( barrel ) );
				VectorCopy( parent->lightingOrigin, barrel.lightingOrigin );
				barrel.shadowPlane = parent->shadowPlane;
				barrel.renderfx = parent->renderfx;

				if (i == 0)
				{
					barrel.hModel = trap_R_RegisterModel("models/weapons2/stun_baton/baton_barrel.md3");
				}
				else if (i == 1)
				{
					barrel.hModel = trap_R_RegisterModel("models/weapons2/stun_baton/baton_barrel2.md3");
				}
				else
				{
					barrel.hModel = trap_R_RegisterModel("models/weapons2/stun_baton/baton_barrel3.md3");
				}
				angles[YAW] = 0;
				angles[PITCH] = 0;
				angles[ROLL] = 0;

				AnglesToAxis( angles, barrel.axis );
				
				if (i == 0)
				{
					CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if (i == 1)
				{
					CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel2" );
				}
				else
				{
					CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel3" );
				}
				CG_AddWeaponWithPowerups( &barrel, cent->currentState.powerups );

				i++;
			}
		}
		else
		{
			// add the spinning barrel
			if ( weapon->barrelModel ) {
				memset( &barrel, 0, sizeof( barrel ) );
				VectorCopy( parent->lightingOrigin, barrel.lightingOrigin );
				barrel.shadowPlane = parent->shadowPlane;
				barrel.renderfx = parent->renderfx;
			if (cent->currentState.eFlags2 & EF2_WP_OPTION_6  )
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/SE-44C/blaster_pistol.md3");
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/f11d_blaster/blaster.md3");
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/psg/disruptor.md3");
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/STCompRifle/bowcaster.md3");
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/FWMB-10/heavy_repeater.md3");
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons/CarboniteRifle/model.md3");
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{				
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/junglerifle/c_rifle.md3");
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/minigun/minigun.md3");
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons/Packered_MortarGun/model.md3");
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/concussion_new/c_rifle.md3");
				}
				else
				{
				barrel.hModel = weapon->barrelModel;
				}
			
			}
			else if (cent->currentState.eFlags2 & EF2_WP_OPTION_5  )
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/Glie-44/blaster_pistol.md3");
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/EL-16/blaster.md3");
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/tusken_rifle/tusken_rifle.md3");
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/Bowcaster_heavy/model.md3");
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/dc-17m/dc-17m.md3");
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/CR-25_icerifle/rifle.md3");
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{				
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/CR-1_cannon/rifle.md3");
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/z6_rotary/rotary_cannon.md3");
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons/Packered_MortarGun/model.md3");
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/noweap/noweap.md3");
				}
				else
				{
				barrel.hModel = weapon->barrelModel;
				}
			
			}
			else if (cent->currentState.eFlags2  & EF2_WP_OPTION_4  )
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/westar_if/blaster_pistol.md3");
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/sad_e5/blaster.md3");
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/proj_rifle/proj_rifle.md3");
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/canderous_blaster/cand_blaster.md3");
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/t-21/t-21.md3");
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/CR-24_flamerifle/rifle.md3");
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{				
				//barrel.hModel = trap_R_RegisterModel("models/weapons/ACP_ArrayGun/model.md3");
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/geonosian/sonicrifle.md3");
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/e60r_launcher/e60r_launcher.md3");
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/noweap/noweap.md3");
				}
				else
				{
				barrel.hModel = weapon->barrelModel;
				}
			
			}
			else if (cent->currentState.eFlags2  & EF2_WP_OPTION_3  )
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/dc-17/dc-17.md3");
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/dc-15s/blaster.md3");
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/clone_disruptor/clone_disruptor.md3");
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/wbowcaster/wbowcaster1.md3");
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/dc-15a/dc-15a.md3");
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/dc-17p/demp2.md3");
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons/DoubleBarrel_ArrayGun/model.md3");
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons/PulseCannon/model.md3");
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/cw_launcher/cw_launcher.md3");
				}
				else if(cent->currentState.weapon == WP_THERMAL)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/sonic_detonator/sonic_det.md3");
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/sc-10_holdout/sc-10_holdout.md3");
				}
				else
				{
				barrel.hModel = weapon->barrelModel;
				}
			
			}
			else if (cent->currentState.eFlags2  & EF2_WP_OPTION_2  )
			{

				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/dh-17/dh-17_FA.md3");
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/a280/a280.md3");
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/DLT20A/dlt20a.md3");
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/ee-3/ee-3.md3");
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/dlt-18_repeater/dlt-18_repeater.md3");
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/beamRIFLE/c_rifle.md3");
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons/Bryar_Rifle/model.md3");
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons/LJ-70_ConcRifle/model.md3");
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/MiniMag_launcher/launcher.md3");
				}
				else if(cent->currentState.weapon == WP_THERMAL)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/plasma/plasma.md3");
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				//barrel.hModel = trap_R_RegisterModel("models/weapons2/s5_heavy_pistol/s5_pistol.md3");
				}
				else
				{
				barrel.hModel = weapon->barrelModel;
				}
			
			}
			else
			{
				barrel.hModel = weapon->barrelModel;
			}
				angles[YAW] = 0;
				angles[PITCH] = 0;
				angles[ROLL] = 0;

				AnglesToAxis( angles, barrel.axis );

			if (cent->currentState.eFlags2 & EF2_WP_OPTION_6)
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{				
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{				
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{				
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{				
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else
				{
				CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
			
			}
			else if (cent->currentState.eFlags2 & EF2_WP_OPTION_5  )
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{				
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{				
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{				
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{				
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else
				{
				CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
			
			}
			else if (cent->currentState.eFlags2  & EF2_WP_OPTION_4  )
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{				
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{				
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{				
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{				
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else
				{
				CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
			
			}
			else if (cent->currentState.eFlags2  & EF2_WP_OPTION_3  )
			{
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else
				{
				CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
			
			}
			else if (cent->currentState.eFlags2  & EF2_WP_OPTION_2  )
			{			
				if(cent->currentState.weapon == WP_BRYAR_PISTOL)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BLASTER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_DISRUPTOR)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BOWCASTER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_REPEATER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_DEMP2)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_FLECHETTE)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_CONCUSSION)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_ROCKET_LAUNCHER)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else if(cent->currentState.weapon == WP_BRYAR_OLD)
				{
				//CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
				else
				{
				CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
				}
			
			}
			else
			{
				CG_PositionRotatedEntityOnTag( &barrel, parent/*&gun*/, /*weapon->weaponModel*/weapon->handsModel, "tag_barrel" );
			}

				CG_AddWeaponWithPowerups( &barrel, cent->currentState.powerups );
			}
		}
	}
/*
Ghoul2 Insert End
*/

	/* World weapons use their Ghoul2 bolt below.  Their MD3 gun is empty,
	 * so resolving tag_flash here wasted a renderer call for every remote
	 * actor and overwrote the local first-person muzzle with an invalid point. */
	if (!thirdPerson)
	{
		memset (&flash, 0, sizeof(flash));
		{
			orientation_t tag;
			int k;
			if (trap_R_LerpTag(&tag, gun.hModel, gun.oldframe, gun.frame, 1.0f - gun.backlerp, "tag_flash") > 0)
			{
				VectorCopy(gun.origin, flash.origin);
				for (k = 0; k < 3; k++) VectorMA(flash.origin, tag.origin[k], gun.axis[k], flash.origin);
				MatrixMultiply(tag.axis, gun.axis, flash.axis);
				CG_OBP_RecordVisualMuzzle(cent, qfalse, leftweap, flash.origin);
			}
			else
			{
				/* Same conservative model-origin fallback as legacy rendering;
				 * never cache a nonexistent tag as a real launch position. */
				VectorCopy(gun.origin, flash.origin);
				AxisCopy(gun.axis, flash.axis);
			}
		}
		if (!leftweap || (CG_UsesTrackedDualMuzzleFlash(cent) && CG_DualMuzzleFlashActive(cent, qtrue)))
			VectorCopy(flash.origin, cg.lastFPFlashPoint);
	}

	// Do special charge bits
	//-----------------------
	//[TrueView]
	//Make the guns do their charging visual in True View.
	if ( (ps || cg.renderingThirdPerson || cg.predictedPlayerState.clientNum != cent->currentState.number || cg_trueguns.integer) &&
	//if ( (ps || cg.renderingThirdPerson || cg.predictedPlayerState.clientNum != cent->currentState.number) &&
	//[/TrueView]
		( ( cent->currentState.modelindex2 == WEAPON_CHARGING_ALT && cent->currentState.weapon == WP_BRYAR_PISTOL ) ||
		  ( cent->currentState.modelindex2 == WEAPON_CHARGING_ALT && cent->currentState.weapon == WP_BRYAR_OLD ) ||
		  ( cent->currentState.weapon == WP_BOWCASTER && cent->currentState.modelindex2 == WEAPON_CHARGING ) ||
		  ( cent->currentState.weapon == WP_DEMP2 && cent->currentState.modelindex2 == WEAPON_CHARGING_ALT) ) )
	{
		int		shader = 0;
		float	val = 0.0f;
		float	scale = 1.0f;
		addspriteArgStruct_t fxSArgs;
		vec3_t flashorigin, flashdir;

		//[DualPistols]
		int	wpmdlidx = 2;

		if (leftweap == qfalse)
			wpmdlidx = 1;
		//[/DualPistols]

		if (!thirdPerson)
		{
			VectorCopy(flash.origin, flashorigin);
			VectorCopy(flash.axis[0], flashdir);
		}
		else
		{
			mdxaBone_t 		boltMatrix;

			if (!trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), wpmdlidx))
			{ //it's quite possible that we may have have no weapon model and be in a valid state, so return here if this is the case
				return;
			}

			// go away and get me the bolt position for this frame please
 			if (!(trap_G2API_GetBoltMatrix(cent->ghoul2, wpmdlidx, 0, &boltMatrix, newAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale)))
			{	// Couldn't find bolt point.
				return;
			}
			
			BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, flashorigin);
			BG_GiveMeVectorFromMatrix(&boltMatrix, POSITIVE_X, flashdir);
		}

		if ( cent->currentState.weapon == WP_BRYAR_PISTOL )
		{
		val = ( cg.time - cent->currentState.constantLight ) * 0.001f;	
		if (cent->currentState.eFlags2 & EF2_WP_OPTION_6  )
		{
			shader = cgs.media.redFrontFlash;
		}
		else if (cent->currentState.eFlags2 & EF2_WP_OPTION_5  )
		{
			shader = cgs.media.purpleFrontFlash;
		}
		else if (cent->currentState.eFlags2  & EF2_WP_OPTION_4  )
		{
			shader = cgs.media.yellowFrontFlash;
		}
		else if (cent->currentState.eFlags2 & EF2_WP_OPTION_3  )
		{
			shader = cgs.media.blueFrontFlash;
		}
		else if (cent->currentState.eFlags2  & EF2_WP_OPTION_2  )
		{
			shader = cgs.media.greenFrontFlash;
		}
		else
		{
			shader = cgs.media.orangeFrontFlash;
		}			
			
			
		}
		if (
			cent->currentState.weapon == WP_BRYAR_OLD)
		{
			// Hardcoded max charge time of 1 second
		val = ( cg.time - cent->currentState.constantLight ) * 0.001f;
		if (cent->currentState.eFlags2 & EF2_WP_OPTION_6  )
		{
			shader = cgs.media.orangeFrontFlash;
		}			
		else if (cent->currentState.eFlags2 & EF2_WP_OPTION_5  )
		{
			shader = cgs.media.whiteFrontFlash;
		}
		else if (cent->currentState.eFlags2  & EF2_WP_OPTION_4  )
		{
			shader = cgs.media.redFrontFlash;
		}
		else if (cent->currentState.eFlags2 & EF2_WP_OPTION_3  )
		{
			shader = cgs.media.redFrontFlash;
		}
		else if (cent->currentState.eFlags2  & EF2_WP_OPTION_2  )
		{
			shader = cgs.media.orangeFrontFlash;
		}
		else
		{
			shader = cgs.media.greenFrontFlash;
		}
		}
		else if ( cent->currentState.weapon == WP_BOWCASTER )
		{
			// Hardcoded max charge time of 1 second
			val = ( cg.time - cent->currentState.constantLight ) * 0.001f;
		if (cent->currentState.eFlags2 & EF2_WP_OPTION_6  )
		{
			/* shader = cgs.media.orangeFrontFlash; */
		}
		else if (cent->currentState.eFlags2 & EF2_WP_OPTION_5  )
		{
			shader = cgs.media.purpleFrontFlash;
		}
		else if (cent->currentState.eFlags2  & EF2_WP_OPTION_4  )
		{
			shader = cgs.media.yellowFrontFlash;
		}
		else if (cent->currentState.eFlags2 & EF2_WP_OPTION_3  )
		{
			shader = cgs.media.blueFrontFlash;
		}
		else if (cent->currentState.eFlags2  & EF2_WP_OPTION_2  )
		{
			shader = cgs.media.redFrontFlash;
		}
		else
		{
			shader = cgs.media.greenFrontFlash;
		}
			
		}
		else if ( cent->currentState.weapon == WP_DEMP2 )
		{
			val = ( cg.time - cent->currentState.constantLight ) * 0.001f;
		if (cent->currentState.eFlags2 & EF2_WP_OPTION_6  )
		{
//			shader = cgs.media.blueFrontFlash;
		}
		else if (cent->currentState.eFlags2 & EF2_WP_OPTION_5  )
		{
//			shader = cgs.media.greenFrontFlash;
		}
		else if (cent->currentState.eFlags2  & EF2_WP_OPTION_4  )
		{
//			shader = cgs.media.yellowFrontFlash;
		}
		else if (cent->currentState.eFlags2 & EF2_WP_OPTION_3  )
		{
			shader = cgs.media.lightningFlash;
		}
		else if (cent->currentState.eFlags2  & EF2_WP_OPTION_2  )
		{
			shader = cgs.media.lightningFlash;
		}
		else
		{
			shader = cgs.media.lightningFlash;
		}
			scale = 1.75f;
		}

		if ( val < 0.0f )
		{
			val = 0.0f;
		}
		else if ( val > 1.0f )
		{
			val = 1.0f;
			if (ps && cent->currentState.number == ps->clientNum)
			{
				CGCam_Shake( /*0.1f*/0.1f, 1 );
			}
		}
		else
		{
			if (ps && cent->currentState.number == ps->clientNum)
			{
				CGCam_Shake( val * val * /*0.3f*/0.3f, 100 );
			}
		}

		val += random() * 0.5f;

		VectorCopy(flashorigin, fxSArgs.origin);
		VectorClear(fxSArgs.vel);
		VectorClear(fxSArgs.accel);
		fxSArgs.scale = 3.0f*val*scale;
		fxSArgs.dscale = 0.0f;
		fxSArgs.sAlpha = 0.7f;
		fxSArgs.eAlpha = 0.7f;
		fxSArgs.rotation = random()*360;
		fxSArgs.bounce = 0.0f;
		fxSArgs.life = 1.0f;
		fxSArgs.shader = shader;
		fxSArgs.flags = 0x08000000;

		//FX_AddSprite( flash.origin, NULL, NULL, 3.0f * val, 0.0f, 0.7f, 0.7f, WHITE, WHITE, random() * 360, 0.0f, 1.0f, shader, FX_USE_ALPHA );
		trap_FX_AddSprite(&fxSArgs);
	}

	// make sure we aren't looking at cg.predictedPlayerEntity for LG
	nonPredictedCent = &cg_entities[cent->currentState.clientNum];

	// if the index of the nonPredictedCent is not the same as the clientNum
	// then this is a fake player (like on teh single player podiums), so
	// go ahead and use the cent
	if( ( nonPredictedCent - cg_entities ) != cent->currentState.clientNum ) {
		nonPredictedCent = cent;
	}

	// add the flash
	if ( CG_UsesTrackedDualMuzzleFlash( cent ) )
	{
		/*
		The entity-wide muzzleFlashTime is shared by both view/world models.
		For dual pistols it must not authorize the other hand: only the hand
		stamped by CG_FireWeapon may render this event's flash.
		*/
		if ( !CG_DualMuzzleFlashActive( cent, leftweap ) )
		{
			return;
		}
	}
	else
	{
		// impulse flash
		if ( cg.time - cent->muzzleFlashTime > MUZZLE_FLASH_TIME )
		{
			return;
		}
	}

	/* R144: avoid remote Ghoul2 bolt work and cosmetic FX during mass-fire spikes. */
	if ( CG_OBP_CullRemoteMuzzleFlash( cent ) )
	{
		return;
	}

	/* Remote impulse effects already last longer than the muzzle window and
	 * CG_OBP_PlayMuzzleEffect submits each hand only once in a mass battle.
	 * On the following frames, avoid asking Ghoul2 for the same unused muzzle
	 * and rebuilding its effect axis.  A separate flash light still needs a
	 * current position, as do local/view and continuous weapon effects.  Keep
	 * this after charge rendering and the flash-window checks: those paths
	 * are deliberately independent of the impulse-effect stamp. */
	if (thirdPerson && cent->currentState.number != cg.predictedPlayerState.clientNum &&
		!weapon->flashDlightColor[0] && !weapon->flashDlightColor[1] && !weapon->flashDlightColor[2] &&
		CG_OBP_MassFirePresentation())
	{
		const int side = leftweap ? 1 : 0;
		int flashTime = cent->muzzleFlashTime;
		if (CG_UsesTrackedDualMuzzleFlash(cent) &&
			cent->currentState.number >= 0 && cent->currentState.number < MAX_GENTITIES)
			flashTime = s_dualMuzzleFlashTime[cent->currentState.number][side];

		/* Match the impulse families in CG_OBP_PlayMuzzleEffect. */
		if (cent->muzzleEffectTime[side] == flashTime &&
			(weaponNum == WP_BRYAR_PISTOL || weaponNum == WP_BLASTER ||
			 weaponNum == WP_BOWCASTER || weaponNum == WP_REPEATER || weaponNum == WP_BRYAR_OLD))
			return;
	}

	//[TrueView]
	if ( ps || cg.renderingThirdPerson || cg_trueguns.integer 
		|| cent->currentState.number != cg.predictedPlayerState.clientNum ) 
	//if ( ps || cg.renderingThirdPerson ||
	//		cent->currentState.number != cg.predictedPlayerState.clientNum ) 
	//[/TrueView]
	{	// Make sure we don't do the thirdperson model effects for the local player if we're in first person
		vec3_t flashorigin, flashdir;
		vec3_t muzzleFxAxis[3];
		fxHandle_t muzzleFx;

		//[DualPistols]
		int	wpmdlidx = 2;

		if (leftweap == qfalse)
			wpmdlidx = 1;
		//[/DualPistols]

		if (!thirdPerson)
		{
			/* Reuse the viewmodel tag already resolved above. */
			VectorCopy(flash.origin, flashorigin);
			VectorCopy(flash.axis[0], flashdir);
		}
		else
		{
			mdxaBone_t 		boltMatrix;

			if (!trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), wpmdlidx))
			{ //it's quite possible that we may have have no weapon model and be in a valid state, so return here if this is the case
				return;
			}

			// go away and get me the bolt position for this frame please
 			if (!(trap_G2API_GetBoltMatrix(cent->ghoul2, wpmdlidx, 0, &boltMatrix, newAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale)))
			{	// Couldn't find bolt point.
				return;
			}
			
			BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, flashorigin);
			BG_GiveMeVectorFromMatrix(&boltMatrix, POSITIVE_X, flashdir);
			CG_OBP_RecordVisualMuzzle(cent, qtrue, leftweap, flashorigin);
		}

		/*
		Primary and alternate fire use exactly the same visual effect.  The old
		outer `isAltFlash` gate made the regular-fire branch unreachable, which
		is why normal muzzle flashes disappeared for every weapon.  The flash
		eligibility/dual-hand logic above already tells us whether this hand fired;
		there is no need to gate the visual a second time by EF_ALT_FIRING.
		*/
		muzzleFx = CG_GetUnifiedMuzzleEffect( weapon, cent->currentState.eFlags2, (cent->currentState.eFlags & EF_ALT_FIRING) ? qtrue : qfalse );

		/*
		Preserve the model-authored muzzle position but not its inconsistent axis.
		Both first- and third-person muzzle effects now point along the same aim
		direction used by the player state / transmitted entity state.
		*/
		CG_BuildMuzzleEffectAxis( ps, cent, muzzleFxAxis );
		/* Prefer the authored barrel direction when it agrees with aim.
		 * Some imported models use a reversed or perpendicular tag axis. */
		if (VectorNormalize(flashdir) > 0.0f)
		{
			float facing = DotProduct(flashdir, muzzleFxAxis[0]);
			if (facing < -0.75f) { VectorScale(flashdir, -1.0f, flashdir); facing = -facing; }
			if (facing > 0.75f)
			{
				VectorCopy(flashdir, muzzleFxAxis[0]);
				MakeNormalVectors(muzzleFxAxis[0], muzzleFxAxis[1], muzzleFxAxis[2]);
			}
		}

		CG_OBP_PlayMuzzleEffect( cent, muzzleFx, flashorigin, muzzleFxAxis,
			thirdPerson, leftweap );

		// add lightning bolt
		CG_LightningBolt( nonPredictedCent, flashorigin );

		if ( ( weapon->flashDlightColor[0] || weapon->flashDlightColor[1] || weapon->flashDlightColor[2] ) &&
			 CG_OBP_AllowMuzzleDlight( cent, flashorigin ) ) {
			trap_R_AddLightToScene( flashorigin, 300 + (rand()&31), weapon->flashDlightColor[0],
				weapon->flashDlightColor[1], weapon->flashDlightColor[2] );
		}
	}
}

/*
==============
CG_AddViewWeapon

Add the weapon, and flash for the player's view
==============
*/
void CG_AddViewWeapon( playerState_t *ps ) {
	refEntity_t	hand;
	centity_t	*cent;
	clientInfo_t	*ci;
	float		fovOffset;
	vec3_t		angles;
	weaponInfo_t	*weapon;
	int			localClientNum;
	//[TrueView]
	float	cgFov;
	if ( !ps || ps->clientNum < 0 || ps->clientNum >= MAX_CLIENTS )
	{
		return;
	}
	localClientNum = ps->clientNum;


	if(!cg.renderingThirdPerson && (cg_trueguns.integer || cg.predictedPlayerState.weapon == WP_SABER
	|| cg.predictedPlayerState.weapon == WP_MELEE) && cg_truefov.value 
		&& (cg.predictedPlayerState.pm_type != PM_SPECTATOR)
		&& (cg.predictedPlayerState.pm_type != PM_INTERMISSION))
	{
		cgFov = cg_truefov.value;
	}
	else
	{
		cgFov = cg_fov.value;
	}
	//float	cgFov = cg_fov.value;
	//[TrueView]
	

	if (cgFov < 1)
	{
		cgFov = 1;
	}

	//[TrueView]
	//Allow larger Fields of View
	if (cgFov > 180)
	{
		cgFov = 180;
	}
	/*
	if (cgFov > 97)
	{
		cgFov = 97;
	}
	*/
	//[TrueView]

	if ( ps->persistant[PERS_TEAM] == TEAM_SPECTATOR ) {
		return;
	}

	if ( ps->pm_type == PM_INTERMISSION ) {
		return;
	}

	// no gun if in third person view or a camera is active
	//if ( cg.renderingThirdPerson || cg.cameraMode) {
	if ( cg.renderingThirdPerson ) {
		return;
	}

	// allow the gun to be completely removed
	//[TrueView]
	if ( !cg_drawGun.integer || cg.predictedPlayerState.zoomMode || cg_trueguns.integer
		|| cg.predictedPlayerState.weapon == WP_SABER || cg.predictedPlayerState.weapon == WP_MELEE) {
	//if ( !cg_drawGun.integer || cg.predictedPlayerState.zoomMode) {
	//[TrueView]
		vec3_t		origin;

		if ( cg.predictedPlayerState.eFlags & EF_FIRING ) {
			// special hack for lightning gun...
			VectorCopy( cg.refdef.vieworg, origin );
			VectorMA( origin, -8, cg.refdef.viewaxis[2], origin );
			CG_LightningBolt( &cg_entities[ps->clientNum], origin );
		}
		return;
	}

	// don't draw if testing a gun model
	if ( cg.testGun ) {
		return;
	}

	// drop gun lower at higher fov
	if ( cgFov > 90 ) {
		fovOffset = -0.2 * ( cgFov - 90 );
	} else {
		fovOffset = 0;
	}

	if ( ps->weapon <= WP_NONE || ps->weapon >= MAX_WEAPONS )
	{
		return;
	}

	cent = &cg_entities[localClientNum];
	// Prediction is authoritative for the local view weapon. Snapshot entity
	// fields can lag during dense 64-client frames, so keep the view entity
	// synchronized to this playerState rather than another/stale client slot.
	cent->currentState.number = localClientNum;
	cent->currentState.clientNum = localClientNum;
	cent->currentState.eType = ET_PLAYER;
	cent->playerState = ps;
	cent->currentState.weapon = ps->weapon;
	cent->currentState.eFlags = ps->eFlags;
	cent->currentState.eFlags2 = ps->eFlags2;
	cent->currentState.torsoAnim = ps->torsoAnim;
	CG_RegisterWeapon( ps->weapon );
	weapon = &cg_weapons[ ps->weapon ];

	memset (&hand, 0, sizeof(hand));

	// set up gun position
	CG_CalculateWeaponPosition( hand.origin, angles );

	VectorMA( hand.origin, cg_gun_x.value, cg.refdef.viewaxis[0], hand.origin );
	VectorMA( hand.origin, cg_gun_y.value, cg.refdef.viewaxis[1], hand.origin );
	VectorMA( hand.origin, (cg_gun_z.value+fovOffset), cg.refdef.viewaxis[2], hand.origin );

	AnglesToAxis( angles, hand.axis );

	// map torso animations to weapon animations
	if ( cg_gun_frame.integer ) {
		// development tool
		hand.frame = hand.oldframe = cg_gun_frame.integer;
		hand.backlerp = 0;
	} else {
		// The first-person weapon always belongs to the local playerState.
		ci = &cgs.clientinfo[localClientNum];
		hand.frame = CG_MapTorsoToWeaponFrame( ci, cent->pe.torso.frame, ps->torsoAnim );
		hand.oldframe = CG_MapTorsoToWeaponFrame( ci, cent->pe.torso.oldFrame, ps->torsoAnim );
		hand.backlerp = cent->pe.torso.backlerp;

		// Handle the fringe situation where oldframe is invalid
		if ( hand.frame == -1 )
		{
			// If dual weapons are using a static "both hands" torso anim (e.g. BOTH_FORCE_2HANDEDLIGHTNING_HOLD)
			// there may be no anim->weapon-frame mapping, which makes the 1st person viewmodel look frozen.
			// Drive view-weapon recoil frames from the actual firing events (kept per-hand in cent).
			if ( (ps->eFlags & EF_DUAL_WEAPONS) &&
				 ps->torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD &&
				 (ps->weapon == WP_BRYAR_PISTOL || ps->weapon == WP_BRYAR_OLD || ps->weapon == WP_STUN_BATON) )
			{
				int f = CG_DualViewWeaponRecoilFrame( ps, cent, qfalse );
				hand.frame = f;
				hand.oldframe = f;
				hand.backlerp = 0;
			}
			else
			{
				hand.frame = 0;
				hand.oldframe = 0;
				hand.backlerp = 0;
			}
		}
		else if ( hand.oldframe == -1 )
		{
			hand.oldframe = hand.frame;
			hand.backlerp = 0;
		}
	}

	hand.hModel = weapon->handsModel;
	hand.renderfx = RF_DEPTHHACK | RF_FIRST_PERSON;// | RF_MINLIGHT;

	// add everything onto the hand
	//[DualPistols]
	//CG_AddPlayerWeapon( &hand, ps, cent, ps->persistant[PERS_TEAM], angles, qfalse );
	CG_AddPlayerWeapon( &hand, ps, cent, ps->persistant[PERS_TEAM], angles, qfalse,qfalse );
	if((ps->eFlags & EF_DUAL_WEAPONS) && ps->weapon == WP_BRYAR_PISTOL)
	{
		memset (&hand, 0, sizeof(hand));
        
        // set up gun position
        CG_CalculateWeaponPosition( hand.origin, angles );
        
        VectorMA( hand.origin, cg_gun_x.value, cg.refdef.viewaxis[0], hand.origin );
        VectorMA( hand.origin, cg_gun_y.value + 10, cg.refdef.viewaxis[1], hand.origin );
        VectorMA( hand.origin, (cg_gun_z.value+fovOffset), cg.refdef.viewaxis[2], hand.origin );
        AnglesToAxis( angles, hand.axis );

		// map torso animations to weapon animations
        	if ( cg_gun_frame.integer ) {
        		// development tool
        		hand.frame = hand.oldframe = cg_gun_frame.integer;
        		hand.backlerp = 0;
        	} else {
        		// The first-person weapon always belongs to the local playerState.
        		ci = &cgs.clientinfo[localClientNum];
        		hand.frame = CG_MapTorsoToWeaponFrame( ci, cent->pe.torso.frame, ps->torsoAnim );
        		hand.oldframe = CG_MapTorsoToWeaponFrame( ci, cent->pe.torso.oldFrame, ps->torsoAnim );
        		hand.backlerp = cent->pe.torso.backlerp;
        
        		// Handle the fringe situation where oldframe is invalid
        		if ( hand.frame == -1 )
        		{
				if ( (ps->eFlags & EF_DUAL_WEAPONS) &&
					 ps->torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD &&
					 (ps->weapon == WP_BRYAR_PISTOL || ps->weapon == WP_BRYAR_OLD || ps->weapon == WP_STUN_BATON) )
				{
					int f = CG_DualViewWeaponRecoilFrame( ps, cent, qtrue );
					hand.frame = f;
					hand.oldframe = f;
					hand.backlerp = 0;
				}
				else
				{
					hand.frame = 0;
					hand.oldframe = 0;
					hand.backlerp = 0;
				}
        		}
        		else if ( hand.oldframe == -1 )
        		{
        			hand.oldframe = hand.frame;
        			hand.backlerp = 0;
        		}
        	}
			////adasadas
        	hand.hModel = weapon->handsModel;
        	hand.renderfx = RF_DEPTHHACK | RF_FIRST_PERSON;// | RF_MINLIGHT;
        	// add everything onto the hand
        	CG_AddPlayerWeapon( &hand, ps, cent, ps->persistant[PERS_TEAM], angles, qfalse, qtrue );

	}
	else if((ps->eFlags & EF_DUAL_WEAPONS) && ps->weapon == WP_BRYAR_OLD)
	{
		memset (&hand, 0, sizeof(hand));
        
        // set up gun position
        CG_CalculateWeaponPosition( hand.origin, angles );
        
        VectorMA( hand.origin, cg_gun_x.value, cg.refdef.viewaxis[0], hand.origin );
        VectorMA( hand.origin, cg_gun_y.value + 10, cg.refdef.viewaxis[1], hand.origin );
        VectorMA( hand.origin, (cg_gun_z.value+fovOffset), cg.refdef.viewaxis[2], hand.origin );
        AnglesToAxis( angles, hand.axis );

		// map torso animations to weapon animations
        	if ( cg_gun_frame.integer ) {
        		// development tool
        		hand.frame = hand.oldframe = cg_gun_frame.integer;
        		hand.backlerp = 0;
        	} else {
        		// The first-person weapon always belongs to the local playerState.
        		ci = &cgs.clientinfo[localClientNum];
        		hand.frame = CG_MapTorsoToWeaponFrame( ci, cent->pe.torso.frame, ps->torsoAnim );
        		hand.oldframe = CG_MapTorsoToWeaponFrame( ci, cent->pe.torso.oldFrame, ps->torsoAnim );
        		hand.backlerp = cent->pe.torso.backlerp;
        
        		// Handle the fringe situation where oldframe is invalid
        		if ( hand.frame == -1 )
        		{
				if ( (ps->eFlags & EF_DUAL_WEAPONS) &&
					 ps->torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD &&
					 (ps->weapon == WP_BRYAR_PISTOL || ps->weapon == WP_BRYAR_OLD || ps->weapon == WP_STUN_BATON) )
				{
					int f = CG_DualViewWeaponRecoilFrame( ps, cent, qtrue );
					hand.frame = f;
					hand.oldframe = f;
					hand.backlerp = 0;
				}
				else
				{
					hand.frame = 0;
					hand.oldframe = 0;
					hand.backlerp = 0;
				}
        		}
        		else if ( hand.oldframe == -1 )
        		{
        			hand.oldframe = hand.frame;
        			hand.backlerp = 0;
        		}
        	}
			////adasadas
        	hand.hModel = weapon->handsModel;
        	hand.renderfx = RF_DEPTHHACK | RF_FIRST_PERSON;// | RF_MINLIGHT;
        	// add everything onto the hand
        	CG_AddPlayerWeapon( &hand, ps, cent, ps->persistant[PERS_TEAM], angles, qfalse, qtrue );

  	}
	else if((ps->eFlags & EF_DUAL_WEAPONS) && ps->weapon == WP_STUN_BATON)
	{
		memset (&hand, 0, sizeof(hand));
        
        // set up gun position
        CG_CalculateWeaponPosition( hand.origin, angles );
        
        VectorMA( hand.origin, cg_gun_x.value, cg.refdef.viewaxis[0], hand.origin );
        VectorMA( hand.origin, cg_gun_y.value + 10, cg.refdef.viewaxis[1], hand.origin );
        VectorMA( hand.origin, (cg_gun_z.value+fovOffset), cg.refdef.viewaxis[2], hand.origin );
        AnglesToAxis( angles, hand.axis );

		// map torso animations to weapon animations
        	if ( cg_gun_frame.integer ) {
        		// development tool
        		hand.frame = hand.oldframe = cg_gun_frame.integer;
        		hand.backlerp = 0;
        	} else {
        		// The first-person weapon always belongs to the local playerState.
        		ci = &cgs.clientinfo[localClientNum];
        		hand.frame = CG_MapTorsoToWeaponFrame( ci, cent->pe.torso.frame, ps->torsoAnim );
        		hand.oldframe = CG_MapTorsoToWeaponFrame( ci, cent->pe.torso.oldFrame, ps->torsoAnim );
        		hand.backlerp = cent->pe.torso.backlerp;
        
        		// Handle the fringe situation where oldframe is invalid
        		if ( hand.frame == -1 )
        		{
				if ( (ps->eFlags & EF_DUAL_WEAPONS) &&
					 ps->torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD &&
					 (ps->weapon == WP_BRYAR_PISTOL || ps->weapon == WP_BRYAR_OLD || ps->weapon == WP_STUN_BATON) )
				{
					int f = CG_DualViewWeaponRecoilFrame( ps, cent, qtrue );
					hand.frame = f;
					hand.oldframe = f;
					hand.backlerp = 0;
				}
				else
				{
					hand.frame = 0;
					hand.oldframe = 0;
					hand.backlerp = 0;
				}
        		}
        		else if ( hand.oldframe == -1 )
        		{
        			hand.oldframe = hand.frame;
        			hand.backlerp = 0;
        		}
        	}
			////adasadas
        	hand.hModel = weapon->handsModel;
        	hand.renderfx = RF_DEPTHHACK | RF_FIRST_PERSON;// | RF_MINLIGHT;
        	// add everything onto the hand
        	CG_AddPlayerWeapon( &hand, ps, cent, ps->persistant[PERS_TEAM], angles, qfalse, qtrue );

  	}
	//[/DualPistols]
}

/*
==============================================================================

WEAPON SELECTION

==============================================================================
*/
#define ICON_WEAPONS	0
#define ICON_FORCE		1
#define ICON_INVENTORY	2


void CG_DrawIconBackground(void)
{
	int				height,xAdd,x2,y2,t;
//	int				prongLeftX,prongRightX;
	float			inTime = cg.invenSelectTime+WEAPON_SELECT_TIME;
	float			wpTime = cg.weaponSelectTime+WEAPON_SELECT_TIME;
	float			fpTime = cg.forceSelectTime+WEAPON_SELECT_TIME;
//	int				drawType = cgs.media.weaponIconBackground;
//	int				yOffset = 0;

	// don't display if dead
	if ( cg.snap->ps.stats[STAT_HEALTH] <= 0 ) 
	{
		return;
	}

	if (cg_hudFiles.integer)
	{ //simple hud
		return;
	}

	x2 = 30;
	y2 = SCREEN_HEIGHT-70;

	//prongLeftX =x2+37; 
	//prongRightX =x2+544; 

	if (inTime > wpTime)
	{
//		drawType = cgs.media.inventoryIconBackground;
		cg.iconSelectTime = cg.invenSelectTime;

	}
	else
	{
//		drawType = cgs.media.weaponIconBackground;
		cg.iconSelectTime = cg.weaponSelectTime;
	}

	if (fpTime > inTime && fpTime > wpTime)
	{
//		drawType = cgs.media.forceIconBackground;
		cg.iconSelectTime = cg.forceSelectTime;
	}

	if ((cg.iconSelectTime+WEAPON_SELECT_TIME)<cg.time)	// Time is up for the HUD to display
	{
		if (cg.iconHUDActive)		// The time is up, but we still need to move the prongs back to their original position
		{
			t =  cg.time - (cg.iconSelectTime+WEAPON_SELECT_TIME);
			cg.iconHUDPercent = t/ 130.0f;
			cg.iconHUDPercent = 1 - cg.iconHUDPercent;

			if (cg.iconHUDPercent<0)
			{
				cg.iconHUDActive = qfalse;
				cg.iconHUDPercent=0;
			}

			xAdd = (int) 8*cg.iconHUDPercent;

			height = (int) (60.0f*cg.iconHUDPercent);
			//CG_DrawPic( x2+60, y2+30+yOffset, 460, -height, drawType);	// Top half
			//CG_DrawPic( x2+60, y2+30-2+yOffset, 460, height, drawType);	// Bottom half

		}
		else
		{
			xAdd = 0;
		}

		return;
	}
	//prongLeftX =x2+37; 
	//prongRightX =x2+544; 

	if (!cg.iconHUDActive)
	{
		t = cg.time - cg.iconSelectTime;
		cg.iconHUDPercent = t/ 130.0f;

		// Calc how far into opening sequence we are
		if (cg.iconHUDPercent>1)
		{
			cg.iconHUDActive = qtrue;
			cg.iconHUDPercent=1;
		}
		else if (cg.iconHUDPercent<0)
		{
			cg.iconHUDPercent=0;
		}
	}
	else
	{
		cg.iconHUDPercent=1;
	}

	//trap_R_SetColor( colorTable[CT_WHITE] );					
	//height = (int) (60.0f*cg.iconHUDPercent);
	//CG_DrawPic( x2+60, y2+30+yOffset, 460, -height, drawType);	// Top half
	//CG_DrawPic( x2+60, y2+30-2+yOffset, 460, height, drawType);	// Bottom half

	// And now for the prongs
/*	if ((cg.inventorySelectTime+WEAPON_SELECT_TIME)>cg.time)	
	{
		cgs.media.currentBackground = ICON_INVENTORY;
		background = &cgs.media.inventoryProngsOn;
	}
	else if ((cg.weaponSelectTime+WEAPON_SELECT_TIME)>cg.time)	
	{
		cgs.media.currentBackground = ICON_WEAPONS;
	}
	else 
	{
		cgs.media.currentBackground = ICON_FORCE;
		background = &cgs.media.forceProngsOn;
	}
*/
	// Side Prongs
//	trap_R_SetColor( colorTable[CT_WHITE]);					
//	xAdd = (int) 8*cg.iconHUDPercent;
//	CG_DrawPic( prongLeftX+xAdd, y2-10, 40, 80, background);
//	CG_DrawPic( prongRightX-xAdd, y2-10, -40, 80, background);

}

qboolean CG_WeaponCheck(int weap)
{
	//[Reload]
	/*
	if (cg.snap->ps.ammo[weaponData[weap].ammoIndex] < weaponData[weap].energyPerShot &&
		cg.snap->ps.ammo[weaponData[weap].ammoIndex] < weaponData[weap].altEnergyPerShot)
	{
		return qfalse;
	}
	*/
	if(cg.snap->ps.ammo[weaponData[weap].ammoIndex] == -10)
		return qfalse;

	if (weap == WP_DET_PACK && cg.predictedPlayerState.ammo[weaponData[weap].ammoIndex] < 1 &&
		!cg.predictedPlayerState.hasDetPackPlanted)
	{
		return qfalse;
	}

	if(weap == WP_TRIP_MINE && cg.predictedPlayerState.ammo[weaponData[weap].ammoIndex] < 1)
		return qfalse;

	if(weap == WP_THERMAL && cg.predictedPlayerState.ammo[weaponData[weap].ammoIndex] < 1)
		return qfalse;
	//[/Reload]

	return qtrue;
}

/*
===============
CG_WeaponSelectable
===============
*/
static qboolean CG_WeaponSelectable( int i ) {
	/*if ( !cg.snap->ps.ammo[weaponData[i].ammoIndex] ) {
		return qfalse;
	}*/
	if (!i)
	{
		return qfalse;
	}

	//[Reload]
	if (cg.predictedPlayerState.ammo[weaponData[i].ammoIndex] == -10)
	{
		return qfalse;
	}
	//[/Reload]
	

	if (i == WP_DET_PACK && cg.predictedPlayerState.ammo[weaponData[i].ammoIndex] < 1 &&
		!cg.predictedPlayerState.hasDetPackPlanted)
	{
		return qfalse;
	}

	//[Reload]
	if(i == WP_TRIP_MINE && cg.predictedPlayerState.ammo[weaponData[i].ammoIndex] < 1)
		return qfalse;

	if(i == WP_THERMAL && cg.predictedPlayerState.ammo[weaponData[i].ammoIndex] < 1)
		return qfalse;
	//[/Reload]

	if ( ! (cg.predictedPlayerState.stats[ STAT_WEAPONS ] & ( 1 << i ) ) ) {
		return qfalse;
	}

	return qtrue;
}


static qhandle_t CG_SaberTypeWeaponIcon( const playerState_t *ps )
{
	int saberStyle;

	if (!ps)
	{
		return cgs.media.weaponIcons[WP_SABER];
	}

	/*
		saberAnimLevelBase identifies the actual saber type.
		SS_DUAL means two sabers, SS_STAFF means saberstaff, and
		all normal single-saber styles should keep the base lightsaber icon.
		Use saberDrawAnimLevel as a fallback during short transition frames.
	*/
	saberStyle = ps->fd.saberAnimLevelBase;
	if (saberStyle != SS_DUAL && saberStyle != SS_STAFF)
	{
		saberStyle = ps->fd.saberDrawAnimLevel;
	}

	if (saberStyle == SS_DUAL && cgs.media.weaponIcons2[WP_SABER])
	{
		return cgs.media.weaponIcons2[WP_SABER];
	}
	if (saberStyle == SS_STAFF && cgs.media.weaponIcons3[WP_SABER])
	{
		return cgs.media.weaponIcons3[WP_SABER];
	}

	return cgs.media.weaponIcons[WP_SABER];
}

/*
===================
CG_DrawWeaponSelect
===================
*/
void CG_DrawWeaponSelect( void ) {
	int				i;
	int				bits;
	int				count;
	int				smallIconSize,bigIconSize;
	int				x,y,pad;
	int				sideLeftIconCnt,sideRightIconCnt;
	int				sideMax,holdCount;
	int				height;
	int		yOffset = 0;
	qboolean drewConc = qfalse;

	CG_SetHudSelectionIcon(0, 0);

	if (cg.predictedPlayerState.emplacedIndex)
	{ //can't cycle when on a weapon
		cg.weaponSelectTime = 0;
	}

	if ((cg.weaponSelectTime+WEAPON_SELECT_TIME)<cg.time)	// Time is up for the HUD to display
	{
		return;
	}

	// don't display if dead
	if ( cg.predictedPlayerState.stats[STAT_HEALTH] <= 0 ) 
	{
		return;
	}

	// showing weapon select clears pickup item display, but not the blend blob
	cg.itemPickupTime = 0;

	//[IconFlagSync]
	// Weapon alternate icons are chosen from EF_WP_* flags. Do not draw the
	// weapon selection icon while weaponSelect is only a local pending choice;
	// wait until the snapshot/predicted state has the weapon applied, so the
	// EF_WP_* flags belong to the weapon being drawn.
	if (cg.weaponSelect != cg.predictedPlayerState.weapon)
	{
		return;
	}
	//[/IconFlagSync]

	bits = cg.predictedPlayerState.stats[ STAT_WEAPONS ];

	// count the number of weapons owned
	count = 0;

	if ( !CG_WeaponSelectable(cg.weaponSelect) &&
		(cg.weaponSelect == WP_THERMAL || cg.weaponSelect == WP_TRIP_MINE) )
	{ //display this weapon that we don't actually "have" as unhighlighted until it's deselected
	  //since it's selected we must increase the count to display the proper number of valid selectable weapons
		count++;
	}

	for ( i = 1 ; i < WP_NUM_WEAPONS ; i++ ) 
	{
		if ( bits & ( 1 << i ) ) 
		{
			if ( CG_WeaponSelectable(i) ||
				(i != WP_THERMAL && i != WP_TRIP_MINE) )
			{
				count++;
			}
		}
	}

	if (count == 0)	// If no weapons, don't display
	{
		return;
	}

	sideMax = 3;	// Max number of icons on the side

	// Calculate how many icons will appear to either side of the center one
	holdCount = count - 1;	// -1 for the center icon
	if (holdCount == 0)			// No icons to either side
	{
		sideLeftIconCnt = 0;
		sideRightIconCnt = 0;
	}
	else if (count > (2*sideMax))	// Go to the max on each side
	{
		sideLeftIconCnt = sideMax;
		sideRightIconCnt = sideMax;
	}
	else							// Less than max, so do the calc
	{
		sideLeftIconCnt = holdCount/2;
		sideRightIconCnt = holdCount - sideLeftIconCnt;
	}

	if ( cg.weaponSelect == WP_CONCUSSION )
	{
		i = WP_FLECHETTE;
	}
	else
	{
		i = cg.weaponSelect - 1;
	}
	if (i<1)
	{
		i = LAST_USEABLE_WEAPON;
	}

	bigIconSize = cg.predictedPlayerState.m_iVehicleNum ? OBP_HUD_VEHICLE_SELECT_SIZE : OBP_HUD_SELECT_SIZE;
	smallIconSize = bigIconSize / 2;
	pad = 12;

	x = OBP_HUD_SELECT_CENTER;
	y = (cg.predictedPlayerState.m_iVehicleNum ? OBP_HUD_VEHICLE_SELECT_TOP : OBP_HUD_SELECT_TOP)
		+ (bigIconSize - smallIconSize) / 2 - 10;

	// Background
//	memcpy(calcColor, colorTable[CT_WHITE], sizeof(vec4_t));
//	calcColor[3] = .35f;
//	trap_R_SetColor( calcColor);	

				
/*
	// Left side ICONS
	trap_R_SetColor(colorTable[CT_WHITE]);
	// Work backwards from current icon
	holdX = x - ((bigIconSize/2) + pad + smallIconSize);
	height = smallIconSize * 1;//cg.iconHUDPercent;
	drewConc = qfalse;

	for (iconCnt=1;iconCnt<(sideLeftIconCnt+1);i--)
	{
		if ( i == WP_CONCUSSION )
		{
			i--;
		}
		else if ( i == WP_FLECHETTE && !drewConc && cg.weaponSelect != WP_CONCUSSION )
		{
			i = WP_CONCUSSION;
		}
		if (i<1)
		{
			//i = 13;
			//...don't ever do this.
			i = LAST_USEABLE_WEAPON;
		}

		if ( !(bits & ( 1 << i )))	// Does he have this weapon?
		{
			if ( i == WP_CONCUSSION )
			{
				drewConc = qtrue;
				i = WP_ROCKET_LAUNCHER;
			}
			continue;
		}

		if ( !CG_WeaponSelectable(i) &&
			(i == WP_THERMAL || i == WP_TRIP_MINE) )
		{ //Don't show thermal and tripmine when out of them
			continue;
		}

		++iconCnt;					// Good icon

		if (cgs.media.weaponIcons[i] || cgs.media.weaponIcons2[i] || cgs.media.weaponIcons3[i] || cgs.media.weaponIcons4[i] || cgs.media.weaponIcons5[i] || cgs.media.weaponIcons6[i])
		{
			weaponInfo_t	*weaponInfo;
			CG_RegisterWeapon( i );	
			weaponInfo = &cg_weapons[i];

			trap_R_SetColor(colorTable[CT_WHITE]);
			if (!CG_WeaponCheck(i))
			{

				
//				CG_DrawPic( holdX, y+10+yOffset, smallIconSize, smallIconSize, /*weaponInfo->weaponIconNoAmmocgs.media.weaponIcons_NA[i] );
				
			}
			else
			{

				
//				CG_DrawPic( holdX, y+10+yOffset, smallIconSize, smallIconSize, /*weaponInfo->weaponIconcgs.media.weaponIcons[i] );
				
				
			}

			holdX -= (smallIconSize+pad);
		}
		if ( i == WP_CONCUSSION )
		{
			drewConc = qtrue;
			i = WP_ROCKET_LAUNCHER;
		}
	}
*/
	// Current Center Icon
	height = bigIconSize * cg.iconHUDPercent;

		weaponInfo_t	*weaponInfo;
		CG_RegisterWeapon( cg.weaponSelect );	
		weaponInfo = &cg_weapons[cg.weaponSelect];

		trap_R_SetColor( colorTable[CT_WHITE]);
		if ( cg.weaponSelect == WP_SABER )
		{
			qhandle_t saberIcon = CG_SaberTypeWeaponIcon( &cg.predictedPlayerState );

			if ( saberIcon )
			{
				CG_SetHudSelectionIcon(saberIcon, bigIconSize);
			}
		}
		else if (!CG_WeaponCheck(cg.weaponSelect))
		{
				if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_6)
				{
				if(cgs.media.weaponIcons6[cg.weaponSelect])
				{
				CG_SetHudSelectionIcon(cgs.media.weaponIcons6_NA[cg.weaponSelect], bigIconSize);
				}
				}
				else if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_5 )
				{
				if(cgs.media.weaponIcons5[cg.weaponSelect])
				{
				CG_SetHudSelectionIcon(cgs.media.weaponIcons5_NA[cg.weaponSelect], bigIconSize);
				}
				}
				else if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_4 )
				{
				if(cgs.media.weaponIcons4[cg.weaponSelect])
				{
				CG_SetHudSelectionIcon(cgs.media.weaponIcons4_NA[cg.weaponSelect], bigIconSize);
				}
				}
				else if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_3 )
				{
				if(cgs.media.weaponIcons3[cg.weaponSelect])
				{
				CG_SetHudSelectionIcon(cgs.media.weaponIcons3_NA[cg.weaponSelect], bigIconSize);
				}
				}
				else if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_2 )
				{
				if(cgs.media.weaponIcons2[cg.weaponSelect])
				{
				CG_SetHudSelectionIcon(cgs.media.weaponIcons2_NA[cg.weaponSelect], bigIconSize);
				}
				}		
				else
				{
				if(cgs.media.weaponIcons[cg.weaponSelect])
				{
				CG_SetHudSelectionIcon(cgs.media.weaponIcons_NA[cg.weaponSelect], bigIconSize);
				}
				}
			
		}
		else
		{
				if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_6 )
				{
				if(cgs.media.weaponIcons6[cg.weaponSelect])
				{
				CG_SetHudSelectionIcon(cgs.media.weaponIcons6[cg.weaponSelect], bigIconSize);
				}
				}
				else if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_5 )
				{
				if(cgs.media.weaponIcons5[cg.weaponSelect])
				{
				CG_SetHudSelectionIcon(cgs.media.weaponIcons5[cg.weaponSelect], bigIconSize);
				}
				}
				else if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_4 )
				{
				if(cgs.media.weaponIcons4[cg.weaponSelect])
				{
				CG_SetHudSelectionIcon(cgs.media.weaponIcons4[cg.weaponSelect], bigIconSize);
				}
				}
				else if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_3)
				{
				if(cgs.media.weaponIcons3[cg.weaponSelect])
				{
				CG_SetHudSelectionIcon(cgs.media.weaponIcons3[cg.weaponSelect], bigIconSize);
				}
				}
				else if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_2 )
				{
				if(cgs.media.weaponIcons2[cg.weaponSelect])
				{
				CG_SetHudSelectionIcon(cgs.media.weaponIcons2[cg.weaponSelect], bigIconSize);
				}
				}			
				else
				{
				if(cgs.media.weaponIcons[cg.weaponSelect])
				{
				CG_SetHudSelectionIcon(cgs.media.weaponIcons[cg.weaponSelect], bigIconSize);
				}
				}
			
		}
	

	if ( cg.weaponSelect == WP_CONCUSSION )
	{
		i = WP_ROCKET_LAUNCHER;
	}
	else
	{
		i = cg.weaponSelect + 1;
	}
	if (i> LAST_USEABLE_WEAPON)
	{
		i = 1;
	}




/*
	// Right side ICONS
	// Work forwards from current icon

	holdX = x + (bigIconSize/2) + pad;
	height = smallIconSize * cg.iconHUDPercent;
	for (iconCnt=1;iconCnt<(sideRightIconCnt+1);i++)
	{
		if ( i == WP_CONCUSSION )
		{
			i++;
		}
		else if ( i == WP_ROCKET_LAUNCHER && !drewConc && cg.weaponSelect != WP_CONCUSSION )
		{
			i = WP_CONCUSSION;
		}
		if (i>LAST_USEABLE_WEAPON)
		{
			i = 1;
		}

		if ( !(bits & ( 1 << i )))	// Does he have this weapon?
		{
			if ( i == WP_CONCUSSION )
			{
				drewConc = qtrue;
				i = WP_FLECHETTE;
			}
			continue;
		}

		if ( !CG_WeaponSelectable(i) &&
			(i == WP_THERMAL || i == WP_TRIP_MINE) )
		{ //Don't show thermal and tripmine when out of them
			continue;
		}

		++iconCnt;					// Good icon

		if (/*weaponData[i].weaponIcon[0] cgs.media.weaponIcons[i] || cgs.media.weaponIcons2[i] || cgs.media.weaponIcons3[i] || cgs.media.weaponIcons4[i] || cgs.media.weaponIcons5[i] || cgs.media.weaponIcons6[i])
		{
			weaponInfo_t	*weaponInfo;
			CG_RegisterWeapon( i );	
			weaponInfo = &cg_weapons[i];
			// No ammo for this weapon?
			trap_R_SetColor( colorTable[CT_WHITE]);
			if (!CG_WeaponCheck(i))
			{

				
//				CG_DrawPic( holdX, y+10+yOffset, smallIconSize, smallIconSize, cgs.media.weaponIcons_NA[i] );
				
				
			}
			else
			{
				
//				CG_DrawPic( holdX, y+10+yOffset, smallIconSize, smallIconSize, cgs.media.weaponIcons[i] );
				
				
			}


			holdX += (smallIconSize+pad);
		}
		if ( i == WP_CONCUSSION )
		{
			drewConc = qtrue;
			i = WP_FLECHETTE;
		}
	}
*/
	// draw the selected name
	

	if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_6)
	{
	if(showWeaponsName6[cg.weaponSelect])
	{
		CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showWeaponsName6[cg.weaponSelect]), colorTable[CT_ICON_BLUE]);
	}
	}
	else if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_5)
	{
	if(showWeaponsName5[cg.weaponSelect])
	{
		CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showWeaponsName5[cg.weaponSelect]), colorTable[CT_ICON_BLUE]);
	}
	}	
	else if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_4)
	{
	if(showWeaponsName4[cg.weaponSelect])
	{
		CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showWeaponsName4[cg.weaponSelect]), colorTable[CT_ICON_BLUE]);
	}
	}
	else if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_3)
	{
	if(showWeaponsName3[cg.weaponSelect])
	{
		CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showWeaponsName3[cg.weaponSelect]), colorTable[CT_ICON_BLUE]);
	}
	}
	else if(cg.snap->ps.eFlags2 & EF2_WP_OPTION_2 )
	{
	if(showWeaponsName2[cg.weaponSelect])
	{
		CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showWeaponsName2[cg.weaponSelect]), colorTable[CT_ICON_BLUE]);
	}
	}
	else	
	{
	if(showWeaponsName[cg.weaponSelect])
	{
		CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showWeaponsName[cg.weaponSelect]), colorTable[CT_ICON_BLUE]);
	}
	}	
	

	trap_R_SetColor( NULL );
	CG_DrawHudSelectionLabel(NULL, colorTable[CT_ICON_BLUE]);

}


/*
===============
CG_NextWeapon_f
===============
*/
void CG_NextWeapon_f( void ) {
	int		i;
	int		original;

	if ( !cg.snap ) {
		return;
	}
	if ( cg.snap->ps.pm_flags & PMF_FOLLOW ) {
		return;
	}

	if (cg.predictedPlayerState.pm_type == PM_SPECTATOR)
	{
		return;
	}

	if (cg.snap->ps.emplacedIndex)
	{
		return;
	}

	cg.weaponSelectTime = cg.time;
	cg.delaySelectTime = cg.time+WEAPON_SELECT_DELAY_TIME;
	original = cg.weaponSelect;

	for ( i = 0 ; i < WP_NUM_WEAPONS ; i++ ) {
		//*SIGH*... Hack to put concussion rifle before rocketlauncher
		if ( cg.weaponSelect == WP_FLECHETTE )
		{
			cg.weaponSelect = WP_CONCUSSION;
		}
		else if ( cg.weaponSelect == WP_CONCUSSION )
		{
			cg.weaponSelect = WP_ROCKET_LAUNCHER;
		}
		else if ( cg.weaponSelect == WP_DET_PACK )
		{
			cg.weaponSelect = WP_BRYAR_OLD;
		}
		else
		{
			cg.weaponSelect++;
		}
		if ( cg.weaponSelect == WP_NUM_WEAPONS ) {
			cg.weaponSelect = 0;
		}
	//	if ( cg.weaponSelect == WP_STUN_BATON ) {
	//		continue;		// never cycle to gauntlet
	//	}
		if ( CG_WeaponSelectable( cg.weaponSelect ) ) {
			break;
		}
	}
	if ( i == WP_NUM_WEAPONS ) {
		cg.weaponSelect = original;
	}
	else
	{
		trap_S_MuteSound(cg.snap->ps.clientNum, CHAN_WEAPON);
	}
}

/*
===============
CG_PrevWeapon_f
===============
*/
void CG_PrevWeapon_f( void ) {
	int		i;
	int		original;

	if ( !cg.snap ) {
		return;
	}
	if ( cg.snap->ps.pm_flags & PMF_FOLLOW ) {
		return;
	}

	if (cg.predictedPlayerState.pm_type == PM_SPECTATOR)
	{
		return;
	}

	if (cg.snap->ps.emplacedIndex)
	{
		return;
	}

	cg.weaponSelectTime = cg.time;
	cg.delaySelectTime = cg.time+WEAPON_SELECT_DELAY_TIME;
	original = cg.weaponSelect;

	for ( i = 0 ; i < WP_NUM_WEAPONS ; i++ ) {
		//*SIGH*... Hack to put concussion rifle before rocketlauncher
		if ( cg.weaponSelect == WP_ROCKET_LAUNCHER )
		{
			cg.weaponSelect = WP_CONCUSSION;
		}
		else if ( cg.weaponSelect == WP_CONCUSSION )
		{
			cg.weaponSelect = WP_FLECHETTE;
		}
		else if ( cg.weaponSelect == WP_BRYAR_OLD )
		{
			cg.weaponSelect = WP_DET_PACK;
		}
		else
		{
			cg.weaponSelect--;
		}
		if ( cg.weaponSelect == -1 ) {
			cg.weaponSelect = WP_NUM_WEAPONS-1;
		}
	//	if ( cg.weaponSelect == WP_STUN_BATON ) {
	//		continue;		// never cycle to gauntlet
	//	}
		if ( CG_WeaponSelectable( cg.weaponSelect ) ) {
			break;
		}
	}
	if ( i == WP_NUM_WEAPONS ) {
		cg.weaponSelect = original;
	}
	else
	{
		trap_S_MuteSound(cg.snap->ps.clientNum, CHAN_WEAPON);
	}
}

/*
===============
CG_Weapon_f
===============
*/
void CG_Weapon_f( void ) {
	int		num;

	if ( !cg.snap ) {
		return;
	}
	if ( cg.snap->ps.pm_flags & PMF_FOLLOW ) {
		return;
	}

	if (cg.snap->ps.emplacedIndex)
	{
		return;
	}

	num = atoi( CG_Argv( 1 ) );

	if ( num < 1 || num > LAST_USEABLE_WEAPON ) {
		return;
	}

	if (num == 1 && cg.snap->ps.weapon == WP_SABER)
	{
		//[MELEE]
		//Switch to melee when blade is toggled if obp_sabermelee is on
		if (cg.snap->ps.weaponTime < 1)
		{
			if(obp_sabermelee.integer && !cg.snap->ps.saberHolstered && CG_WeaponSelectable(WP_MELEE))
			{
				num = WP_MELEE;

				cg.weaponSelectTime = cg.time;
				cg.delaySelectTime = cg.time+WEAPON_SELECT_DELAY_TIME;
				
				if (cg.weaponSelect != num)
				{
					trap_S_MuteSound(cg.snap->ps.clientNum, CHAN_WEAPON);
				}

				cg.weaponSelect = num;
			}
			else
			{
				trap_SendConsoleCommand("sv_saberswitch\n");
			}
		}
		
		/*
		if (cg.snap->ps.weaponTime < 1)
		{
			trap_SendConsoleCommand("sv_saberswitch\n");
		}
		*/
		//[/MELEE]
		return;
	}

	//rww - hack to make weapon numbers same as single player
	if (num > WP_STUN_BATON)
	{
		//num++;
		num += 2; //I suppose this is getting kind of crazy, what with the wp_melee in there too now.
	}
	else
	{
		if (cg.snap->ps.stats[STAT_WEAPONS] & (1 << WP_SABER))
		{
			num = WP_SABER;
		}
		else
		{
			num = WP_MELEE;
		}
	}

	if (num > LAST_USEABLE_WEAPON+1)
	{ //other weapons are off limits due to not actually being weapon weapons
		return;
	}

	if (num >= WP_THERMAL && num <= WP_DET_PACK)
	{
		int weap, i = 0;

		if (cg.snap->ps.weapon >= WP_THERMAL &&
			cg.snap->ps.weapon <= WP_DET_PACK)
		{
			// already in cycle range so start with next cycle item
			weap = cg.snap->ps.weapon + 1;
		}
		else
		{
			// not in cycle range, so start with thermal detonator
			weap = WP_THERMAL;
		}

		// prevent an endless loop
		while ( i <= 4 )
		{
			if (weap > WP_DET_PACK)
			{
				weap = WP_THERMAL;
			}

			if (CG_WeaponSelectable(weap))
			{
				num = weap;
				break;
			}

			weap++;
			i++;
		}
	}

	if (!CG_WeaponSelectable(num))
	{
		return;
	}

	cg.weaponSelectTime = cg.time;
	cg.delaySelectTime = cg.time+WEAPON_SELECT_DELAY_TIME;

	if ( ! ( cg.snap->ps.stats[STAT_WEAPONS] & ( 1 << num ) ) )
	{
		if (num == WP_SABER)
		{ //don't have saber, try melee on the same slot
			num = WP_MELEE;

			if ( ! ( cg.snap->ps.stats[STAT_WEAPONS] & ( 1 << num ) ) )
			{
				return;
			}
		}
		else
		{
			return;		// don't have the weapon
		}
	}

	if (cg.weaponSelect != num)
	{
		trap_S_MuteSound(cg.snap->ps.clientNum, CHAN_WEAPON);
	}

	cg.weaponSelect = num;
}


//Version of the above which doesn't add +2 to a weapon.  The above can't
//triger WP_MELEE or WP_STUN_BATON.  Derogatory comments go here.
void CG_WeaponClean_f( void ) {
	int		num;

	if ( !cg.snap ) {
		return;
	}
	if ( cg.snap->ps.pm_flags & PMF_FOLLOW ) {
		return;
	}

	if (cg.snap->ps.emplacedIndex)
	{
		return;
	}

	num = atoi( CG_Argv( 1 ) );

	if ( num < 1 || num > LAST_USEABLE_WEAPON ) {
		return;
	}

	if (num == 1 && cg.snap->ps.weapon == WP_SABER)
	{
		if (cg.snap->ps.weaponTime < 1)
		{
			trap_SendConsoleCommand("sv_saberswitch\n");
		}
		return;
	}

	if(num == WP_STUN_BATON) {
		if (cg.snap->ps.stats[STAT_WEAPONS] & (1 << WP_SABER))
		{
			num = WP_SABER;
		}
		else
		{
			num = WP_MELEE;
		}
	}

	if (num > LAST_USEABLE_WEAPON+1)
	{ //other weapons are off limits due to not actually being weapon weapons
		return;
	}

	if (num >= WP_THERMAL && num <= WP_DET_PACK)
	{
		int weap, i = 0;

		if (cg.snap->ps.weapon >= WP_THERMAL &&
			cg.snap->ps.weapon <= WP_DET_PACK)
		{
			// already in cycle range so start with next cycle item
			weap = cg.snap->ps.weapon + 1;
		}
		else
		{
			// not in cycle range, so start with thermal detonator
			weap = WP_THERMAL;
		}

		// prevent an endless loop
		while ( i <= 4 )
		{
			if (weap > WP_DET_PACK)
			{
				weap = WP_THERMAL;
			}

			if (CG_WeaponSelectable(weap))
			{
				num = weap;
				break;
			}

			weap++;
			i++;
		}
	}

	if (!CG_WeaponSelectable(num))
	{
		return;
	}

	cg.weaponSelectTime = cg.time;
	cg.delaySelectTime = cg.time+WEAPON_SELECT_DELAY_TIME;

	if ( ! ( cg.snap->ps.stats[STAT_WEAPONS] & ( 1 << num ) ) )
	{
		if (num == WP_SABER)
		{ //don't have saber, try melee on the same slot
			num = WP_MELEE;

			if ( ! ( cg.snap->ps.stats[STAT_WEAPONS] & ( 1 << num ) ) )
			{
				return;
			}
		}
		else
		{
			return;		// don't have the weapon
		}
	}

	if (cg.weaponSelect != num)
	{
		trap_S_MuteSound(cg.snap->ps.clientNum, CHAN_WEAPON);
	}

	cg.weaponSelect = num;
}



/*
===================
CG_OutOfAmmoChange

The current weapon has just run out of ammo
===================
*/
void CG_OutOfAmmoChange( int oldWeapon )
{

	int		i;

	return;
	cg.weaponSelectTime = cg.time;
	cg.delaySelectTime = cg.time+WEAPON_SELECT_DELAY_TIME;

	for ( i = LAST_USEABLE_WEAPON ; i > 0 ; i-- )	//We don't want the emplaced or turret
	{
		if ( CG_WeaponSelectable( i ) )
		{
			
			if ( 1 == cg_autoswitch.integer && 
				( i == WP_TRIP_MINE || i == WP_DET_PACK || i == WP_THERMAL || i == WP_ROCKET_LAUNCHER) ) // safe weapon switch
			
			//rww - Don't we want to make sure i != one of these if autoswitch is 1 (safe)?
			if (cg_autoswitch.integer != 1 || (i != WP_TRIP_MINE && i != WP_DET_PACK && i != WP_THERMAL && i != WP_ROCKET_LAUNCHER))
			{
				if (i != oldWeapon)
				{ //don't even do anything if we're just selecting the weapon we already have/had
					cg.weaponSelect = i;
					break;
				}
			}
		}
	}

	trap_S_MuteSound(cg.snap->ps.clientNum, CHAN_WEAPON);

}



/*
===================================================================================================

WEAPON EVENTS

===================================================================================================
*/
void CG_GetClientWeaponMuzzleBoltPoint(int clIndex, vec3_t to, qboolean leftweap)//[DualPistols]
//void CG_GetClientWeaponMuzzleBoltPoint(int clIndex, vec3_t to)
{
	centity_t *cent;
	mdxaBone_t	boltMatrix;

	//[DualPistols]
	int	midx = (leftweap ? 2 : 1);

	if (clIndex < 0 || clIndex >= MAX_CLIENTS)
	{
		return;
	}

	cent = &cg_entities[clIndex];

	if (!cent || !cent->ghoul2 || !trap_G2_HaveWeGhoul2Models(cent->ghoul2) ||
		!trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), midx))
	{
		return;
	}

	if (!trap_G2API_GetBoltMatrix(cent->ghoul2, midx, 0, &boltMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale))
		return;
	BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, to);
}

/*
================
CG_FireWeapon

Caused by an EV_FIRE_WEAPON event
================
*/
void CG_FireWeapon( centity_t *cent, qboolean altFire ) {
	entityState_t *ent;
	int				c;
	weaponInfo_t	*weap;
	int mishap = cg.predictedPlayerState.MISHAP_VARIABLE;
	ent = &cent->currentState;
	if ( ent->weapon == WP_NONE ) {
		return;
	}

//	if(!altFire && ent->weapon == WP_FLECHETTE && cg.predictedPlayerState.weaponTime != 100000)
//		return;

	if ( ent->weapon <= WP_NONE || ent->weapon >= MAX_WEAPONS ) {
		return;
	}
	weap = &cg_weapons[ ent->weapon ];

    /* R215: create the visible Sonic front from the same predicted/remote
     * firing event that already produces its muzzle flash. The server
     * impact-style event supplies a second, deduplicated path. */
    if (ent->weapon == WP_CONCUSSION && (ent->eFlags2 & EF2_WP_OPTION_MASK) == EF2_WP_OPTION_4 &&
        (!altFire || !(ent->eFlags2 & EF2_NOALTFIRE)))
    {
        vec3_t start, aim, right, aligned;
        const vec3_t *offset = &WP_MuzzlePoint[WP_CONCUSSION];
        if (ent->number == cg.predictedPlayerState.clientNum)
        {
            VectorCopy(cg.predictedPlayerState.origin, start);
            start[2] += cg.predictedPlayerState.viewheight;
            AngleVectors(cg.predictedPlayerState.viewangles, aim, right, NULL);
        }
        else
        {
            VectorCopy(ent->pos.trBase, start);
            start[2] += (ent->legsAnim == BOTH_CROUCH1WALK || ent->legsAnim == BOTH_CROUCH1IDLE) ?
                CROUCH_VIEWHEIGHT : DEFAULT_VIEWHEIGHT;
            AngleVectors(ent->apos.trBase, aim, right, NULL);
        }
        VectorMA(start, (*offset)[0], aim, start);
        VectorMA(start, (*offset)[1], right, start);
        start[2] += (*offset)[2];
        if (CG_OBP_GetVisualMuzzle(ent->number, 0, WP_CONCUSSION, ent->eFlags2, start, aligned))
            VectorCopy(aligned, start);
        FX_GeonosianShockwaveOnce(ent->number, start, aim, altFire);
    }

	CG_OBP_RecordGunfireEvent();

	// mark the entity as muzzle flashing, so when it is added it will
	// append the flash to the weapon model
	cent->muzzleFlashTime = cg.time;
	cent->muzzleEffectTime[0] = cent->muzzleEffectTime[1] = -1;

	/*
	Track the firing hand for every rendered dual-wield entity, not only the
	predicted player.  The entity-wide muzzleFlashTime cannot distinguish the
	two weapon models.
	*/
	if ( CG_UsesTrackedDualMuzzleFlash( cent ) )
	{
		qboolean firesBoth = qfalse;
		const int entnum = cent->currentState.number;

		if ( entnum >= 0 && entnum < MAX_GENTITIES )
		{
			if ( altFire )
			{
				firesBoth = ent->eventParm == OBP_FIRE_BOTH ||
					((ent->eventParm != OBP_FIRE_LEFT && ent->eventParm != OBP_FIRE_RIGHT) && CG_DualAltFiresBoth(cent));
			}

			if ( firesBoth )
			{
				s_dualMuzzleFlashTime[entnum][0] = cg.time;
				s_dualMuzzleFlashTime[entnum][1] = cg.time;
				s_dualAltMuzzleFlashTime[entnum][0] = altFire ? cg.time : 0;
				s_dualAltMuzzleFlashTime[entnum][1] = altFire ? cg.time : 0;
			}
			else
			{
				/*
				Alternate each firing event.  Clear the opposite hand first so a fast
				automatic sequence can never leave both muzzle effects active together.
				side 0 is the right-hand model; side 1 is the left-hand model.
				*/
				const int side = ent->eventParm == OBP_FIRE_LEFT ? 1 :
					ent->eventParm == OBP_FIRE_RIGHT ? 0 : (s_dualFireSide[entnum] & 1);
				const int otherSide = side ^ 1;

				s_dualMuzzleFlashTime[entnum][otherSide] = 0;
				s_dualAltMuzzleFlashTime[entnum][otherSide] = 0;
				s_dualMuzzleFlashTime[entnum][side] = cg.time;
				s_dualAltMuzzleFlashTime[entnum][side] = altFire ? cg.time : 0;
				s_dualFireSide[entnum] = side ^ 1;
			}
		}
	}

	if (cg.predictedPlayerState.clientNum == cent->currentState.number)
	{/*
		if ((ent->weapon == WP_BRYAR_PISTOL && altFire) ||
			(ent->weapon == WP_BRYAR_OLD && altFire) ||
			(ent->weapon == WP_BOWCASTER && !altFire) ||	
			(ent->weapon == WP_DEMP2 && altFire))*/
		if ((ent->weapon == WP_BRYAR_PISTOL && altFire) ||
				(ent->weapon == WP_BRYAR_OLD && altFire) ||
				(ent->weapon == WP_BOWCASTER && !altFire) ||	
				(ent->weapon == WP_DEMP2 && altFire)
				|| mishap >= 5)
		{
			float val = 0.1;

			if (val > 1.0)
			{
				val = 1.0;
			}
			if (val < 0.1)
			{
				val = 0.1;
			}


			if(mishap >= 5 && mishap <= 8)
				val *= 1;
			else if(mishap > 8 && mishap <= 14)
				val *= 2;
			else if(mishap > 14)
				val *= 3;
			CGCam_Shake( val, 250 );
		}
		else if (ent->weapon == WP_ROCKET_LAUNCHER ||
			(ent->weapon == WP_REPEATER && altFire) ||
			ent->weapon == WP_FLECHETTE ||
			(ent->weapon == WP_CONCUSSION && !altFire))
		{
			float val = 0.1;
			if (ent->weapon == WP_CONCUSSION)
			{
				if (!cg.renderingThirdPerson )//gives an advantage to being in 3rd person, but would look silly otherwise
				{//kick the view back
					cg.kick_angles[PITCH] = flrand( -10, -15 );
					cg.kick_time = cg.time;
				}
			}
			else if (ent->weapon == WP_ROCKET_LAUNCHER)
			{
				val *= 5;
				CGCam_Shake(val, 250);
			}
			else if (ent->weapon == WP_REPEATER || ent->weapon == WP_FLECHETTE)
			{
				val *= 3;
				CGCam_Shake(val, 350);
			}
		}
	}
	// lightning gun only does this this on initial press
	if ( ent->weapon == WP_DEMP2 ) {
		if ( cent->pe.lightningFiring ) {
			return;
		}
	}

	// play quad sound if needed
	//if ( cent->currentState.powerups & ( 1 << PW_OVERLOADED ) ) {
	//	trap_S_StartSound (NULL, cent->currentState.number, CHAN_ITEM, trap_S_RegisterSound("sound/weapons/force/rage.wav") );
	//}

	if(altFire && ent->weapon == WP_BOWCASTER)
		return;
	if(altFire && cent->currentState.eFlags2& EF2_NOALTFIRE)
		return;		
    if (altFire && ent->weapon == WP_REPEATER &&
        (ent->eFlags2 & EF2_WP_OPTION_MASK) == EF2_WP_OPTION_6)
    {
        if (!weap->registered) CG_RegisterWeapon(WP_REPEATER);
        if (weap->altFlashSound6[0])
            trap_S_StartSound(NULL, ent->number, CHAN_WEAPON, weap->altFlashSound6[0]);
        return;
    }
	// play a sound
	if (altFire)
	{
		// play a sound
		for ( c = 0 ; c < 4 ; c++ ) {
			if ( !weap->altFlashSound[c] ) {
				break;
			}
		}
		if ( c > 0 ) {
			c = rand() % c;

				if(cent->currentState.eFlags2 & EF2_WP_OPTION_6)
				{
				if(weap->altFlashSound6[c])
				{
				trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->altFlashSound6[c] );
				}
				}
				else if(cent->currentState.eFlags2 & EF2_WP_OPTION_5 )
				{
				if(weap->altFlashSound5[c])
				{
				trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->altFlashSound5[c] );
				}
				}
				else if(cent->currentState.eFlags2 & EF2_WP_OPTION_4 )
				{
				if(weap->altFlashSound4[c])
				{
				trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->altFlashSound4[c] );
				}
				}
				else if(cent->currentState.eFlags2 & EF2_WP_OPTION_3 )
				{
				if(weap->altFlashSound3[c])
				{
				trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->altFlashSound3[c] );
				}
				}
				else if(cent->currentState.eFlags2 & EF2_WP_OPTION_2 )
				{
				if(weap->altFlashSound2[c])
				{
				trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->altFlashSound2[c] );
				}
				}	
				else
				{
				if(weap->altFlashSound[c])
				{
				trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->altFlashSound[c] );
				}
				}

		}
//		if ( weap->altFlashSnd )
//		{
//			trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->altFlashSnd );
//		}
	}
	else
	{
		// play a sound
		for ( c = 0 ; c < 4 ; c++ ) {
			if ( !weap->flashSound[c] ) {
				break;
			}
		}
		if ( c > 0 ) {
			c = rand() % c;

				if(cent->currentState.eFlags2 & EF2_WP_OPTION_6 )
				{
				if(weap->flashSound6[c])
				{
				trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->flashSound6[c] );
				}
				}
				else if(cent->currentState.eFlags2 & EF2_WP_OPTION_5 )
				{
				if(weap->flashSound5[c])
				{
				trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->flashSound5[c] );
				}
				}
				else if(cent->currentState.eFlags2 & EF2_WP_OPTION_4 )
				{
				if(weap->flashSound4[c])
				{
				trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->flashSound4[c] );
				}
				}
				else if(cent->currentState.eFlags2 & EF2_WP_OPTION_3 )
				{
				if(weap->flashSound3[c])
				{
				trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->flashSound3[c] );
				}
				}
				else if(cent->currentState.eFlags2 & EF2_WP_OPTION_2 )
				{
				if(weap->flashSound2[c])
				{
				trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->flashSound2[c] );
				}
				}
				else
				{
				if(weap->flashSound[c])
				{
				trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->flashSound[c] );
				}
				}
			
		}
	}
}

/* R100: Use the authoritative impact event origin; validate the weapon index
 * before accessing the shared registry. Debug output is opt-in (cg_debugEvents)
 * and throttled so 64-client firefights do not flood the console.
 * No damage, projectile, weapon-index or gameplay fields are changed. */
qboolean CG_VehicleWeaponImpact( centity_t *cent, vec3_t impactOrigin )
{
    const int weaponIndex = cent->currentState.otherEntityNum2;
    fxHandle_t impactEffect;
    vec3_t normal;
    static int lastImpactFxDebugTime = -100000;

    if ( !(cent->currentState.eFlags & EF_JETPACK_ACTIVE) )
    {
        return qfalse;
    }

    if ( weaponIndex <= 0 || weaponIndex >= numVehicleWeapons
        || weaponIndex >= MAX_VEH_WEAPONS )
    {
        if ( cg_debugEvents.integer && cg.time - lastImpactFxDebugTime >= 1500 )
        {
            CG_Printf("OBP vehicle impact: INVALID weapon index %d (loaded %d, capacity %d), ent %d\n",
                weaponIndex, numVehicleWeapons - 1, MAX_VEH_WEAPONS - 1,
                cent->currentState.number);
            lastImpactFxDebugTime = cg.time;
        }
        return qfalse; // Keep existing stock impact fallback.
    }

    BG_EnsureVehWeaponAssetsLoaded( weaponIndex );
	impactEffect = g_vehWeaponInfo[weaponIndex].iImpactFX;
    if ( cg_debugEvents.integer && cg.time - lastImpactFxDebugTime >= 1500 )
    {
        CG_Printf("OBP vehicle impact: weapon %d (%s), FX handle %d, ent %d, pos (%.0f %.0f %.0f)\n",
            weaponIndex, g_vehWeaponInfo[weaponIndex].name
                ? g_vehWeaponInfo[weaponIndex].name : "unnamed",
            impactEffect, cent->currentState.number,
            impactOrigin[0], impactOrigin[1], impactOrigin[2]);
        lastImpactFxDebugTime = cg.time;
    }
    if ( !impactEffect )
    {
        return qfalse; // Avoid suppressing normal impact behavior.
    }

    ByteToDir( cent->currentState.eventParm, normal );
    trap_FX_PlayEffectID( impactEffect, impactOrigin, normal, -1, -1 );
    return qtrue;
}

/*
=================
CG_MissileHitWall

Caused by an EV_MISSILE_MISS event, or directly by local bullet tracing
=================
*/
void CG_MissileHitWall(int weapon, int clientNum, vec3_t origin, vec3_t dir, impactSound_t soundType, qboolean altFire, int charge) 
{
	int parm;
	vec3_t up={0,0,1};

	switch( weapon )
	{
	case WP_STUN_BATON:
		FX_DestructionHitWall( origin, dir );
		break;
	case WP_BRYAR_PISTOL:
		if ( altFire )
		{
			parm = charge;
			FX_BryarAltHitWall( origin, dir, parm );
		}
		else
		{
			FX_BryarHitWall( origin, dir );
		}
		break;

	case WP_CONCUSSION:
		FX_ConcussionHitWall( origin, dir );
		break;

	case WP_BRYAR_OLD:
		if ( altFire )
		{
			parm = charge;
			FX_BryarOldAltHitWall( origin, dir, parm );
		}
		else
		{
			FX_BryarOldHitWall( origin, dir );
		}
		break;

	case WP_TURRET:
		FX_TurretHitWall( origin, dir );
		break;

	case WP_BLASTER:
		FX_BlasterWeaponHitWall( origin, dir );
		break;

	case WP_DISRUPTOR:
		FX_DisruptorAltMiss( origin, dir );
		break;

	case WP_BOWCASTER:
		FX_BowcasterHitWall( origin, dir );
		break;

	case WP_REPEATER:
		if ( altFire )
		{
			FX_RepeaterAltHitWall( origin, dir );
		}
		else
		{
			FX_RepeaterHitWall( origin, dir );
		}
		break;

	case WP_DEMP2:
		if (altFire)
		{
			trap_FX_PlayEffectID(cgs.effects.mAltDetonate, origin, dir, -1, -1);
		}
		else
		{
			FX_DEMP2_HitWall( origin, dir );
		}
		break;

	case WP_FLECHETTE:
		/*if (altFire)
		{
			CG_SurfaceExplosion(origin, dir, 20.0f, 12.0f, qtrue);
		}
		else
		*/
		if (!altFire)
		{
			FX_FlechetteWeaponHitWall( origin, dir );
		}
		break;

	case WP_ROCKET_LAUNCHER:
		trap_FX_PlayEffectID( cgs.effects.incineraryExplosionEffect, origin, dir, -1, -1 );

		break;

	case WP_THERMAL:
		trap_FX_PlayEffectID( cgs.effects.thermalExplosionEffect, origin, dir, -1, -1 );
		break;

	case WP_EMPLACED_GUN:
		//FIXME: Its own effect?
		FX_BlasterWeaponHitWall( origin, dir );
		break;



	}
}

void CG_MissileHitWall2(int weapon, int clientNum, vec3_t origin, vec3_t dir, impactSound_t soundType, qboolean altFire, int charge) 
{
	int parm;
	vec3_t up={0,0,1};

	switch( weapon )
	{
	case WP_STUN_BATON:
		FX_DestructionHitWall( origin, dir );
		break;
	case WP_BRYAR_PISTOL:
		if ( altFire )
		{
			parm = charge;
			FX_BryarAltHitWall( origin, dir, parm );
		}
		else
		{
			FX_BryarHitWall( origin, dir );
		}
		break;

	case WP_CONCUSSION:
		FX_ConcussionHitWall2( origin, dir );	
		break;

	case WP_BRYAR_OLD:
		if ( altFire )
		{
			parm = charge;
			FX_BryarOldAltHitWall( origin, dir, parm );
		}
		else
		{
			FX_BryarOldHitWall( origin, dir );
		}
		break;

	case WP_TURRET:
		FX_TurretHitWall( origin, dir );
		break;

	case WP_BLASTER:
		FX_BlasterWeaponHitWall( origin, dir );
		break;

	case WP_DISRUPTOR:
		FX_DisruptorAltMiss( origin, dir );
		break;

	case WP_BOWCASTER:
		FX_BowcasterHitWall( origin, dir );
		break;

	case WP_REPEATER:
		if ( altFire )
		{
			FX_RepeaterAltHitWall2( origin, dir );
		}
		else
		{
			FX_RepeaterHitWall( origin, dir );
		}
		break;

	case WP_DEMP2:
			FX_DEMP2_HitWall2( origin, dir );
		break;

	case WP_FLECHETTE:
		/*if (altFire)
		{
			CG_SurfaceExplosion(origin, dir, 20.0f, 12.0f, qtrue);
		}
		else
		*/
		if (!altFire)
		{
			FX_FlechetteWeaponHitWall( origin, dir );
		}
		break;

	case WP_ROCKET_LAUNCHER:
		trap_FX_PlayEffectID( cgs.effects.thermalExplosionEffect, origin, dir, -1, -1 );
		break;

	case WP_THERMAL:
		trap_FX_PlayEffectID(cgs.effects.incineraryExplosionEffect, origin, dir, -1, -1);
		break;

	case WP_EMPLACED_GUN:
		//FIXME: Its own effect?
		FX_BlasterWeaponHitWall( origin, dir );
		break;



	}
}

void CG_MissileHitWall3(int weapon, int clientNum, vec3_t origin, vec3_t dir, impactSound_t soundType, qboolean altFire, int charge) 
{
	int parm;
	vec3_t up={0,0,1};

	switch( weapon )
	{
	case WP_STUN_BATON:
		FX_DestructionHitWall( origin, dir );
		break;
	case WP_BRYAR_PISTOL:
		if ( altFire )
		{
			parm = charge;
			FX_BryarAltHitWall( origin, dir, parm );
		}
		else
		{
			FX_BryarHitWall( origin, dir );
		}
		break;

	case WP_CONCUSSION:
		FX_ConcussionHitWall3( origin, dir );

		break;

	case WP_BRYAR_OLD:
		if ( altFire )
		{
			parm = charge;
			FX_BryarOldAltHitWall( origin, dir, parm );
		}
		else
		{
			FX_BryarOldHitWall( origin, dir );
		}
		break;

	case WP_TURRET:
		FX_TurretHitWall( origin, dir );
		break;

	case WP_BLASTER:
		FX_BlasterWeaponHitWall( origin, dir );
		break;

	case WP_DISRUPTOR:
		FX_DisruptorAltMiss( origin, dir );
		break;

	case WP_BOWCASTER:
		FX_BowcasterHitWall( origin, dir );
		break;

	case WP_REPEATER:
		if ( altFire )
		{
			FX_RepeaterAltHitWall3( origin, dir );
		}
		else
		{
			FX_RepeaterHitWall( origin, dir );
		}
		break;

	case WP_DEMP2:
		FX_DEMP2_HitWall3( origin, dir );
		break;

	case WP_FLECHETTE:
		/*if (altFire)
		{
			CG_SurfaceExplosion(origin, dir, 20.0f, 12.0f, qtrue);
		}
		else
		*/
		if (!altFire)
		{
			FX_FlechetteWeaponHitWall( origin, dir );
		}
		break;

	case WP_ROCKET_LAUNCHER:
		trap_FX_PlayEffectID( cgs.effects.thermalExplosionEffect, origin, dir, -1, -1 );
		break;

	case WP_THERMAL:		
		trap_FX_PlayEffectID( cgs.effects.dioxisExplosionEffect, origin, dir, -1, -1 );
		break;

	case WP_EMPLACED_GUN:
		//FIXME: Its own effect?
		FX_BlasterWeaponHitWall( origin, dir );
		break;



	}
}

void CG_MissileHitWall4(int weapon, int clientNum, vec3_t origin, vec3_t dir, impactSound_t soundType, qboolean altFire, int charge) 
{
	int parm;
	vec3_t up={0,0,1};

	switch( weapon )
	{
	case WP_STUN_BATON:
		FX_DestructionHitWall( origin, dir );
		break;
	case WP_BRYAR_PISTOL:
		if ( altFire )
		{
			parm = charge;
			FX_BryarAltHitWall( origin, dir, parm );
		}
		else
		{
			FX_BryarHitWall( origin, dir );
		}
		break;

	case WP_CONCUSSION:
		FX_ConcussionHitWall4( origin, dir );
		break;

	case WP_BRYAR_OLD:
		if ( altFire )
		{
			parm = charge;
			FX_BryarOldAltHitWall( origin, dir, parm );
		}
		else
		{
			FX_BryarOldHitWall( origin, dir );
		}
		break;

	case WP_TURRET:
		FX_TurretHitWall( origin, dir );
		break;

	case WP_BLASTER:
		FX_BlasterWeaponHitWall( origin, dir );
		break;

	case WP_DISRUPTOR:
		FX_DisruptorAltMiss( origin, dir );
		break;

	case WP_BOWCASTER:
		FX_BowcasterHitWall( origin, dir );
		break;

	case WP_REPEATER:
		if ( altFire )
		{
			FX_RepeaterAltHitWall4( origin, dir );
		}
		else
		{
			FX_RepeaterHitWall( origin, dir );
		}
		break;

	case WP_DEMP2:
		FX_DEMP2_HitWall4( origin, dir );
		break;

	case WP_FLECHETTE:
		/*if (altFire)
		{
			CG_SurfaceExplosion(origin, dir, 20.0f, 12.0f, qtrue);
		}
		else
		*/
		if (!altFire)
		{
			FX_FlechetteWeaponHitWall( origin, dir );
		}
		break;

	case WP_ROCKET_LAUNCHER:
		trap_FX_PlayEffectID( cgs.effects.incineraryExplosionEffect, origin, dir, -1, -1 );
		break;

	case WP_THERMAL:
		trap_FX_PlayEffectID( cgs.effects.ionExplosionEffect	, origin, dir, -1, -1 );
		break;

	case WP_EMPLACED_GUN:
		//FIXME: Its own effect?
		FX_BlasterWeaponHitWall( origin, dir );
		break;



	}
}

void CG_MissileHitWall5(int weapon, int clientNum, vec3_t origin, vec3_t dir, impactSound_t soundType, qboolean altFire, int charge) 
{
	int parm;
	vec3_t up={0,0,1};

	switch( weapon )
	{
	case WP_STUN_BATON:
		FX_DestructionHitWall( origin, dir );
		break;
	case WP_BRYAR_PISTOL:
		if ( altFire )
		{
			parm = charge;
			FX_BryarAltHitWall( origin, dir, parm );
		}
		else
		{
			FX_BryarHitWall( origin, dir );
		}
		break;

	case WP_CONCUSSION:
		FX_ConcussionHitWall5( origin, dir );
		break;

	case WP_BRYAR_OLD:
		if ( altFire )
		{
			parm = charge;
			FX_BryarOldAltHitWall( origin, dir, parm );
		}
		else
		{
			FX_BryarOldHitWall( origin, dir );
		}
		break;

	case WP_TURRET:
		FX_TurretHitWall( origin, dir );
		break;

	case WP_BLASTER:
		FX_BlasterWeaponHitWall( origin, dir );
		break;

	case WP_DISRUPTOR:
		FX_DisruptorAltMiss( origin, dir );
		break;

	case WP_BOWCASTER:
		FX_BowcasterHitWall( origin, dir );
		break;

	case WP_REPEATER:
		if ( altFire )
		{
			FX_RepeaterAltHitWall5( origin, dir );
		}
		else
		{
			FX_RepeaterHitWall( origin, dir );
		}
		break;

	case WP_DEMP2:
		FX_DEMP2_HitWall5( origin, dir );
		break;

	case WP_FLECHETTE:
		/*if (altFire)
		{
			CG_SurfaceExplosion(origin, dir, 20.0f, 12.0f, qtrue);
		}
		else
		*/
		if (!altFire)
		{
			FX_FlechetteWeaponHitWall( origin, dir );
		}
		break;

	case WP_ROCKET_LAUNCHER:
		trap_FX_PlayEffectID( cgs.effects.thermalExplosionEffect, origin, dir, -1, -1 );
		break;

	case WP_THERMAL:
		trap_FX_PlayEffectID( cgs.effects.sonicExplosionEffect	, origin, dir, -1, -1 );
		break;

	case WP_EMPLACED_GUN:
		//FIXME: Its own effect?
		FX_BlasterWeaponHitWall( origin, dir );
		break;



	}
}

void CG_MissileHitWall6(int weapon, int clientNum, vec3_t origin, vec3_t dir, impactSound_t soundType, qboolean altFire, int charge) 
{
	int parm;
	vec3_t up={0,0,1};

	switch( weapon )
	{
	case WP_STUN_BATON:
		FX_DestructionHitWall( origin, dir );
		break;
	case WP_BRYAR_PISTOL:
		if ( altFire )
		{
			parm = charge;
			FX_BryarAltHitWall( origin, dir, parm );
		}
		else
		{
			FX_BryarHitWall( origin, dir );
		}
		break;

	case WP_CONCUSSION:
		FX_ConcussionHitWall6( origin, dir );
		break;

	case WP_BRYAR_OLD:
		if ( altFire )
		{
			parm = charge;
			FX_BryarOldAltHitWall( origin, dir, parm );
		}
		else
		{
			FX_BryarOldHitWall( origin, dir );
		}
		break;

	case WP_TURRET:
		FX_TurretHitWall( origin, dir );
		break;

	case WP_BLASTER:
		FX_BlasterWeaponHitWall( origin, dir );
		break;

	case WP_DISRUPTOR:
		FX_DisruptorHitWall( origin, dir );
		break;

	case WP_BOWCASTER:
		FX_BowcasterHitWall( origin, dir );
		break;

	case WP_REPEATER:
		if ( altFire )
		{
			FX_RepeaterAltHitWall6( origin, dir );
		}
		else
		{
			FX_RepeaterHitWall( origin, dir );
		}
		break;

	case WP_DEMP2:
		FX_DEMP2_HitWall6( origin, dir );
		break;

	case WP_FLECHETTE:
		/*if (altFire)
		{
			CG_SurfaceExplosion(origin, dir, 20.0f, 12.0f, qtrue);
		}
		else
		*/
		if (!altFire)
		{
			FX_FlechetteWeaponHitWall( origin, dir );
		}
		break;

	case WP_ROCKET_LAUNCHER:
		trap_FX_PlayEffectID( cgs.effects.incineraryExplosionEffect, origin, dir, -1, -1 );
		break;

	case WP_THERMAL:
		trap_FX_PlayEffectID( cgs.effects.flashExplosionEffect	, origin, dir, -1, -1 );
		break;

	case WP_EMPLACED_GUN:
		//FIXME: Its own effect?
		FX_BlasterWeaponHitWall( origin, dir );
		break;



	}
}
/*
=================
CG_MissileHitPlayer
=================
*/
void CG_MissileHitPlayer(int weapon, vec3_t origin, vec3_t dir, int entityNum, qboolean altFire) 
{
	qboolean	humanoid = qtrue;
	vec3_t up={0,0,1};

	/*
	// NOTENOTE Non-portable code from single player
	if ( cent->gent )
	{
		other = &g_entities[cent->gent->s.otherEntityNum];

		if ( other->client && other->client->playerTeam == TEAM_BOTS )
		{
			humanoid = qfalse;
		}
	}
	*/	

	// NOTENOTE No bleeding in this game
//	CG_Bleed( origin, entityNum );

	// some weapons will make an explosion with the blood, while
	// others will just make the blood
	switch ( weapon ) {
	case WP_STUN_BATON:
		FX_DestructionHitPlayer( origin, dir, humanoid );
		break;
	case WP_BRYAR_PISTOL:
		if ( altFire )
		{
			FX_BryarAltHitPlayer( origin, dir, humanoid );
		}
		else
		{
			FX_BryarHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_CONCUSSION:

		FX_ConcussionHitPlayer( origin, dir, humanoid );	
		break;

	case WP_BRYAR_OLD:
		if ( altFire )
		{
			FX_BryarOldAltHitPlayer( origin, dir, humanoid );
		}
		else
		{
			FX_BryarOldHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_TURRET:
		FX_TurretHitPlayer( origin, dir, humanoid );
		break;

	case WP_BLASTER:
		FX_BlasterWeaponHitPlayer( origin, dir, humanoid );
		break;

	case WP_DISRUPTOR:
		FX_DisruptorAltHit( origin, dir);
		break;

	case WP_BOWCASTER:
		FX_BowcasterHitPlayer( origin, dir, humanoid );
		break;

	case WP_REPEATER:
		if ( altFire )
		{
			FX_RepeaterAltHitPlayer( origin, dir, humanoid );
		}
		else
		{
			FX_RepeaterHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_DEMP2:
		// Do a full body effect here for some more feedback
		// NOTENOTE The chaining of the demp2 is not yet implemented.
		/*
		if ( other )
		{
			other->s.powerups |= ( 1 << PW_DISINT_1 );
			other->client->ps.powerups[PW_DISINT_1] = cg.time + 650;
		}
		*/
			FX_DEMP2_HitPlayer( origin, dir, humanoid );
		break;

	case WP_FLECHETTE:
		FX_FlechetteWeaponHitPlayer( origin, dir, humanoid );
		break;

	case WP_ROCKET_LAUNCHER:
		trap_FX_PlayEffectID( cgs.effects.incineraryExplosionEffect, origin, dir, -1, -1 );
		break;
	case WP_THERMAL:
		trap_FX_PlayEffectID( cgs.effects.thermalExplosionEffect, origin, dir, -1, -1 );
		break;
	case WP_EMPLACED_GUN:
		//FIXME: Its own effect?
		FX_BlasterWeaponHitPlayer( origin, dir, humanoid );
		break;

	default:
		break;
	}
}
void CG_MissileHitPlayer2(int weapon, vec3_t origin, vec3_t dir, int entityNum, qboolean altFire) 
{
	qboolean	humanoid = qtrue;
	vec3_t up={0,0,1};

	/*
	// NOTENOTE Non-portable code from single player
	if ( cent->gent )
	{
		other = &g_entities[cent->gent->s.otherEntityNum];

		if ( other->client && other->client->playerTeam == TEAM_BOTS )
		{
			humanoid = qfalse;
		}
	}
	*/	

	// NOTENOTE No bleeding in this game
//	CG_Bleed( origin, entityNum );

	// some weapons will make an explosion with the blood, while
	// others will just make the blood
	switch ( weapon ) {
	case WP_STUN_BATON:
		FX_DestructionHitPlayer( origin, dir, humanoid );
		break;
	case WP_BRYAR_PISTOL:
		if ( altFire )
		{
			FX_BryarAltHitPlayer( origin, dir, humanoid );
		}
		else
		{
			FX_BryarHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_CONCUSSION:
		FX_ConcussionHitPlayer2( origin, dir, humanoid );
		break;

	case WP_BRYAR_OLD:
		if ( altFire )
		{
			FX_BryarOldAltHitPlayer( origin, dir, humanoid );
		}
		else
		{
			FX_BryarOldHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_TURRET:
		FX_TurretHitPlayer( origin, dir, humanoid );
		break;

	case WP_BLASTER:
		FX_BlasterWeaponHitPlayer( origin, dir, humanoid );
		break;

	case WP_DISRUPTOR:
		FX_DisruptorAltHit( origin, dir);
		break;

	case WP_BOWCASTER:
		FX_BowcasterHitPlayer( origin, dir, humanoid );
		break;

	case WP_REPEATER:
		if ( altFire )
		{
			FX_RepeaterAltHitPlayer2( origin, dir, humanoid );
		}
		else
		{
			FX_RepeaterHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_DEMP2:
		// Do a full body effect here for some more feedback
		// NOTENOTE The chaining of the demp2 is not yet implemented.
		/*
		if ( other )
		{
			other->s.powerups |= ( 1 << PW_DISINT_1 );
			other->client->ps.powerups[PW_DISINT_1] = cg.time + 650;
		}
		*/
			FX_DEMP2_HitPlayer2( origin, dir, humanoid );		
		break;

	case WP_FLECHETTE:
		FX_FlechetteWeaponHitPlayer( origin, dir, humanoid );
		break;

	case WP_ROCKET_LAUNCHER:
		trap_FX_PlayEffectID( cgs.effects.thermalExplosionEffect, origin, dir, -1, -1 );

		break;
	case WP_THERMAL:
		trap_FX_PlayEffectID(cgs.effects.incineraryExplosionEffect, origin, dir, -1, -1);
		break;
	case WP_EMPLACED_GUN:
		//FIXME: Its own effect?
		FX_BlasterWeaponHitPlayer( origin, dir, humanoid );
		break;

	default:
		break;
	}
}
void CG_MissileHitPlayer3(int weapon, vec3_t origin, vec3_t dir, int entityNum, qboolean altFire) 
{
	qboolean	humanoid = qtrue;
	vec3_t up={0,0,1};

	/*
	// NOTENOTE Non-portable code from single player
	if ( cent->gent )
	{
		other = &g_entities[cent->gent->s.otherEntityNum];

		if ( other->client && other->client->playerTeam == TEAM_BOTS )
		{
			humanoid = qfalse;
		}
	}
	*/	

	// NOTENOTE No bleeding in this game
//	CG_Bleed( origin, entityNum );

	// some weapons will make an explosion with the blood, while
	// others will just make the blood
	switch ( weapon ) {
	case WP_STUN_BATON:
		FX_DestructionHitPlayer( origin, dir, humanoid );
		break;
	case WP_BRYAR_PISTOL:
		if ( altFire )
		{
			FX_BryarAltHitPlayer( origin, dir, humanoid );
		}
		else
		{
			FX_BryarHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_CONCUSSION:
		FX_ConcussionHitPlayer3( origin, dir, humanoid );
		break;

	case WP_BRYAR_OLD:
		if ( altFire )
		{
			FX_BryarOldAltHitPlayer( origin, dir, humanoid );
		}
		else
		{
			FX_BryarOldHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_TURRET:
		FX_TurretHitPlayer( origin, dir, humanoid );
		break;

	case WP_BLASTER:
		FX_BlasterWeaponHitPlayer( origin, dir, humanoid );
		break;

	case WP_DISRUPTOR:
		FX_DisruptorAltHit( origin, dir);
		break;

	case WP_BOWCASTER:
		FX_BowcasterHitPlayer( origin, dir, humanoid );
		break;

	case WP_REPEATER:
		if ( altFire )
		{
			FX_RepeaterAltHitPlayer3( origin, dir, humanoid );
		}
		else
		{
			FX_RepeaterHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_DEMP2:
		// Do a full body effect here for some more feedback
		// NOTENOTE The chaining of the demp2 is not yet implemented.
		/*
		if ( other )
		{
			other->s.powerups |= ( 1 << PW_DISINT_1 );
			other->client->ps.powerups[PW_DISINT_1] = cg.time + 650;
		}
		*/
			FX_DEMP2_HitPlayer3( origin, dir, humanoid );	
		break;

	case WP_FLECHETTE:
		FX_FlechetteWeaponHitPlayer( origin, dir, humanoid );
		break;

	case WP_ROCKET_LAUNCHER:
		trap_FX_PlayEffectID( cgs.effects.thermalExplosionEffect, origin, dir, -1, -1 );	
		break;
	case WP_THERMAL:
		trap_FX_PlayEffectID( cgs.effects.dioxisExplosionEffect, origin, dir, -1, -1 );
		break;
	case WP_EMPLACED_GUN:
		//FIXME: Its own effect?
		FX_BlasterWeaponHitPlayer( origin, dir, humanoid );
		break;

	default:
		break;
	}
}
void CG_MissileHitPlayer4(int weapon, vec3_t origin, vec3_t dir, int entityNum, qboolean altFire) 
{
	qboolean	humanoid = qtrue;
	vec3_t up={0,0,1};

	/*
	// NOTENOTE Non-portable code from single player
	if ( cent->gent )
	{
		other = &g_entities[cent->gent->s.otherEntityNum];

		if ( other->client && other->client->playerTeam == TEAM_BOTS )
		{
			humanoid = qfalse;
		}
	}
	*/	

	// NOTENOTE No bleeding in this game
//	CG_Bleed( origin, entityNum );

	// some weapons will make an explosion with the blood, while
	// others will just make the blood
	switch ( weapon ) {
	case WP_STUN_BATON:
		FX_DestructionHitPlayer( origin, dir, humanoid );
		break;
	case WP_BRYAR_PISTOL:
		if ( altFire )
		{
			FX_BryarAltHitPlayer( origin, dir, humanoid );
		}
		else
		{
			FX_BryarHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_CONCUSSION:

		FX_ConcussionHitPlayer4( origin, dir, humanoid );	
		break;

	case WP_BRYAR_OLD:
		if ( altFire )
		{
			FX_BryarOldAltHitPlayer( origin, dir, humanoid );
		}
		else
		{
			FX_BryarOldHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_TURRET:
		FX_TurretHitPlayer( origin, dir, humanoid );
		break;

	case WP_BLASTER:
		FX_BlasterWeaponHitPlayer( origin, dir, humanoid );
		break;

	case WP_DISRUPTOR:
		FX_DisruptorAltHit( origin, dir);
		break;

	case WP_BOWCASTER:
		FX_BowcasterHitPlayer( origin, dir, humanoid );
		break;

	case WP_REPEATER:
		if ( altFire )
		{
			FX_RepeaterAltHitPlayer4( origin, dir, humanoid );
		}
		else
		{
			FX_RepeaterHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_DEMP2:
		// Do a full body effect here for some more feedback
		// NOTENOTE The chaining of the demp2 is not yet implemented.
		/*
		if ( other )
		{
			other->s.powerups |= ( 1 << PW_DISINT_1 );
			other->client->ps.powerups[PW_DISINT_1] = cg.time + 650;
		}
		*/
			FX_DEMP2_HitPlayer4( origin, dir, humanoid );	
		break;

	case WP_FLECHETTE:
		FX_FlechetteWeaponHitPlayer( origin, dir, humanoid );
		break;

	case WP_ROCKET_LAUNCHER:
		trap_FX_PlayEffectID( cgs.effects.incineraryExplosionEffect, origin, dir, -1, -1 );
		break;
	case WP_THERMAL:
		trap_FX_PlayEffectID( cgs.effects.ionExplosionEffect	, origin, dir, -1, -1 );
		break;
	case WP_EMPLACED_GUN:
		//FIXME: Its own effect?
		FX_BlasterWeaponHitPlayer( origin, dir, humanoid );
		break;

	default:
		break;
	}
}

void CG_MissileHitPlayer5(int weapon, vec3_t origin, vec3_t dir, int entityNum, qboolean altFire) 
{
	qboolean	humanoid = qtrue;
	vec3_t up={0,0,1};

	/*
	// NOTENOTE Non-portable code from single player
	if ( cent->gent )
	{
		other = &g_entities[cent->gent->s.otherEntityNum];

		if ( other->client && other->client->playerTeam == TEAM_BOTS )
		{
			humanoid = qfalse;
		}
	}
	*/	

	// NOTENOTE No bleeding in this game
//	CG_Bleed( origin, entityNum );

	// some weapons will make an explosion with the blood, while
	// others will just make the blood
	switch ( weapon ) {
	case WP_STUN_BATON:
		FX_DestructionHitPlayer( origin, dir, humanoid );
		break;
	case WP_BRYAR_PISTOL:
		if ( altFire )
		{
			FX_BryarAltHitPlayer( origin, dir, humanoid );
		}
		else
		{
			FX_BryarHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_CONCUSSION:

		FX_ConcussionHitPlayer5( origin, dir, humanoid );	
		break;

	case WP_BRYAR_OLD:
		if ( altFire )
		{
			FX_BryarOldAltHitPlayer( origin, dir, humanoid );
		}
		else
		{
			FX_BryarOldHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_TURRET:
		FX_TurretHitPlayer( origin, dir, humanoid );
		break;

	case WP_BLASTER:
		FX_BlasterWeaponHitPlayer( origin, dir, humanoid );
		break;

	case WP_DISRUPTOR:
		FX_DisruptorAltHit( origin, dir);
		break;

	case WP_BOWCASTER:
		FX_BowcasterHitPlayer( origin, dir, humanoid );
		break;

	case WP_REPEATER:
		if ( altFire )
		{
			FX_RepeaterAltHitPlayer5( origin, dir, humanoid );
		}
		else
		{
			FX_RepeaterHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_DEMP2:
		// Do a full body effect here for some more feedback
		// NOTENOTE The chaining of the demp2 is not yet implemented.
		/*
		if ( other )
		{
			other->s.powerups |= ( 1 << PW_DISINT_1 );
			other->client->ps.powerups[PW_DISINT_1] = cg.time + 650;
		}
		*/
			FX_DEMP2_HitPlayer5( origin, dir, humanoid );	
		break;

	case WP_FLECHETTE:
		FX_FlechetteWeaponHitPlayer( origin, dir, humanoid );
		break;

	case WP_ROCKET_LAUNCHER:
		trap_FX_PlayEffectID( cgs.effects.thermalExplosionEffect, origin, dir, -1, -1 );
		break;
	case WP_THERMAL:
		trap_FX_PlayEffectID( cgs.effects.sonicExplosionEffect	, origin, dir, -1, -1 );
		break;
	case WP_EMPLACED_GUN:
		//FIXME: Its own effect?
		FX_BlasterWeaponHitPlayer( origin, dir, humanoid );
		break;

	default:
		break;
	}
}

void CG_MissileHitPlayer6(int weapon, vec3_t origin, vec3_t dir, int entityNum, qboolean altFire) 
{
	qboolean	humanoid = qtrue;
	vec3_t up={0,0,1};

	/*
	// NOTENOTE Non-portable code from single player
	if ( cent->gent )
	{
		other = &g_entities[cent->gent->s.otherEntityNum];

		if ( other->client && other->client->playerTeam == TEAM_BOTS )
		{
			humanoid = qfalse;
		}
	}
	*/	

	// NOTENOTE No bleeding in this game
//	CG_Bleed( origin, entityNum );

	// some weapons will make an explosion with the blood, while
	// others will just make the blood
	switch ( weapon ) {
	case WP_STUN_BATON:
		FX_DestructionHitPlayer( origin, dir, humanoid );
		break;
	case WP_BRYAR_PISTOL:
		if ( altFire )
		{
			FX_BryarAltHitPlayer( origin, dir, humanoid );
		}
		else
		{
			FX_BryarHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_CONCUSSION:

		FX_ConcussionHitPlayer6( origin, dir, humanoid );	
		break;

	case WP_BRYAR_OLD:
		if ( altFire )
		{
			FX_BryarOldAltHitPlayer( origin, dir, humanoid );
		}
		else
		{
			FX_BryarOldHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_TURRET:
		FX_TurretHitPlayer( origin, dir, humanoid );
		break;

	case WP_BLASTER:
		FX_BlasterWeaponHitPlayer( origin, dir, humanoid );
		break;

	case WP_DISRUPTOR:
		FX_DisruptorAltHit( origin, dir);
		break;

	case WP_BOWCASTER:
		FX_BowcasterHitPlayer( origin, dir, humanoid );
		break;

	case WP_REPEATER:
		if ( altFire )
		{
			FX_RepeaterAltHitPlayer6( origin, dir, humanoid );
		}
		else
		{
			FX_RepeaterHitPlayer( origin, dir, humanoid );
		}
		break;

	case WP_DEMP2:
		// Do a full body effect here for some more feedback
		// NOTENOTE The chaining of the demp2 is not yet implemented.
		/*
		if ( other )
		{
			other->s.powerups |= ( 1 << PW_DISINT_1 );
			other->client->ps.powerups[PW_DISINT_1] = cg.time + 650;
		}
		*/
			FX_DEMP2_HitPlayer6( origin, dir, humanoid );	
		break;

	case WP_FLECHETTE:
		FX_FlechetteWeaponHitPlayer( origin, dir, humanoid );
		break;

	case WP_ROCKET_LAUNCHER:
		trap_FX_PlayEffectID( cgs.effects.incineraryExplosionEffect, origin, dir, -1, -1 );
		break;
	case WP_THERMAL:
		trap_FX_PlayEffectID( cgs.effects.flashExplosionEffect	, origin, dir, -1, -1 );
		break;
	case WP_EMPLACED_GUN:
		//FIXME: Its own effect?
		FX_BlasterWeaponHitPlayer( origin, dir, humanoid );
		break;

	default:
		break;
	}
}
/*
============================================================================

BULLETS

============================================================================
*/


/*
======================
CG_CalcMuzzlePoint
======================
*/
qboolean CG_CalcMuzzlePoint( int entityNum, vec3_t muzzle ) {
	vec3_t		forward, right;
	vec3_t		gunpoint;
	centity_t	*cent;
	int			anim;

	if ( entityNum == cg.snap->ps.clientNum )
	{ //I'm not exactly sure why we'd be rendering someone else's crosshair, but hey.
		int weapontype = cg.snap->ps.weapon;
		vec3_t weaponMuzzle;
		centity_t *pEnt = &cg_entities[cg.predictedPlayerState.clientNum];

		VectorCopy(WP_MuzzlePoint[weapontype], weaponMuzzle);

		if (weapontype == WP_DISRUPTOR || weapontype == WP_STUN_BATON || weapontype == WP_MELEE || weapontype == WP_SABER)
		{
			VectorClear(weaponMuzzle);
		}

		if (cg.renderingThirdPerson)
		{
			VectorCopy( pEnt->lerpOrigin, gunpoint );
			AngleVectors( pEnt->lerpAngles, forward, right, NULL );
		}
		else
		{
			VectorCopy( cg.refdef.vieworg, gunpoint );
			AngleVectors( cg.refdef.viewangles, forward, right, NULL );
		}

		if (weapontype == WP_EMPLACED_GUN && cg.snap->ps.emplacedIndex)
		{
			centity_t *gunEnt = &cg_entities[cg.snap->ps.emplacedIndex];

			if (gunEnt)
			{
				vec3_t pitchConstraint;

				VectorCopy(gunEnt->lerpOrigin, gunpoint);
				gunpoint[2] += 46;

				if (cg.renderingThirdPerson)
				{
					VectorCopy(pEnt->lerpAngles, pitchConstraint);
				}
				else
				{
					VectorCopy(cg.refdef.viewangles, pitchConstraint);
				}

				if (pitchConstraint[PITCH] > 40)
				{
					pitchConstraint[PITCH] = 40;
				}
				AngleVectors( pitchConstraint, forward, right, NULL );
			}
		}

		VectorCopy(gunpoint, muzzle);

		VectorMA(muzzle, weaponMuzzle[0], forward, muzzle);
		VectorMA(muzzle, weaponMuzzle[1], right, muzzle);

		if (weapontype == WP_EMPLACED_GUN && cg.snap->ps.emplacedIndex)
		{
			//Do nothing
		}
		else if (cg.renderingThirdPerson)
		{
			muzzle[2] += cg.snap->ps.viewheight + weaponMuzzle[2];
		}
		else
		{
			muzzle[2] += weaponMuzzle[2];
		}

		return qtrue;
	}

	cent = &cg_entities[entityNum];
	if ( !cent->currentValid ) {
		return qfalse;
	}

	VectorCopy( cent->currentState.pos.trBase, muzzle );

	AngleVectors( cent->currentState.apos.trBase, forward, NULL, NULL );
	anim = cent->currentState.legsAnim;
	if ( anim == BOTH_CROUCH1WALK || anim == BOTH_CROUCH1IDLE ) {
		muzzle[2] += CROUCH_VIEWHEIGHT;
	} else {
		muzzle[2] += DEFAULT_VIEWHEIGHT;
	}

	VectorMA( muzzle, 14, forward, muzzle );

	return qtrue;

}



/*
Ghoul2 Insert Start
*/

// create one instance of all the weapons we are going to use so we can just copy this info into each clients gun ghoul2 object in fast way
static void *g2WeaponInstances[MAX_WEAPONS];
static void *g2WeaponInstances2[MAX_WEAPONS];//[DualPistols]
static void *g2WeaponInstances3[MAX_WEAPONS];//[Option1]
static void *g2WeaponInstances4[MAX_WEAPONS];//[Option1DualPistols]
static void *g2WeaponInstances5[MAX_WEAPONS];//[Option2]
static void *g2WeaponInstances6[MAX_WEAPONS];//[Option2DualPistols]
static void *g2WeaponInstances7[MAX_WEAPONS];//[Option3]
static void *g2WeaponInstances8[MAX_WEAPONS];//[Option3DualPistols]
static void *g2WeaponInstances9[MAX_WEAPONS];//[Option4]
static void *g2WeaponInstances10[MAX_WEAPONS];//[Option3DualPistols]
static void *g2WeaponInstances11[MAX_WEAPONS];//[Option5]
static void *g2WeaponInstances12[MAX_WEAPONS];//[Option3DualPistols]
//[VisualWeapons]
void *g2HolsterWeaponInstances[MAX_WEAPONS];
void *g2HolsterWeaponInstances2[MAX_WEAPONS];
void *g2HolsterWeaponInstances3[MAX_WEAPONS];
void *g2HolsterWeaponInstances4[MAX_WEAPONS];
void *g2HolsterWeaponInstances5[MAX_WEAPONS];
void *g2HolsterWeaponInstances6[MAX_WEAPONS];
void *g2HolsterWeaponInstances7[MAX_WEAPONS];
void *g2HolsterWeaponInstances8[MAX_WEAPONS];
void *g2HolsterWeaponInstances9[MAX_WEAPONS];
void *g2HolsterWeaponInstances10[MAX_WEAPONS];
void *g2HolsterWeaponInstances11[MAX_WEAPONS];
void *g2HolsterWeaponInstances12[MAX_WEAPONS];
//[/VisualWeapons]
void CG_InitG2Weapons(void)
{
	int i = 0;
	gitem_t		*item;
	memset(g2WeaponInstances, 0, sizeof(g2WeaponInstances));
	memset(s_weaponOptionFlags, 0, sizeof(s_weaponOptionFlags));
	memset(s_weaponOptionFlagsValid, 0, sizeof(s_weaponOptionFlagsValid));
	memset(s_weaponOptionFlagsAuthoritative, 0, sizeof(s_weaponOptionFlagsAuthoritative));
	memset(s_dualWeaponFlags, 0, sizeof(s_dualWeaponFlags));
	memset(s_dualWeaponFlagsValid, 0, sizeof(s_dualWeaponFlagsValid));
	memset(s_dualMuzzleFlashTime, 0, sizeof(s_dualMuzzleFlashTime));
	memset(s_dualAltMuzzleFlashTime, 0, sizeof(s_dualAltMuzzleFlashTime));
	memset(s_dualFireSide, 0, sizeof(s_dualFireSide));
	memset(s_obpMuzzleSamples, 0, sizeof(s_obpMuzzleSamples));
	memset(g2WeaponInstances2, 0, sizeof(g2WeaponInstances2));//[DualPistols]
	memset(g2WeaponInstances3, 0, sizeof(g2WeaponInstances3));//[Option1]
	memset(g2WeaponInstances4, 0, sizeof(g2WeaponInstances4));//[Option1DualPistols]
	memset(g2WeaponInstances5, 0, sizeof(g2WeaponInstances5));//[Option2]
	memset(g2WeaponInstances6, 0, sizeof(g2WeaponInstances6));//[Option2DualPistols]
	memset(g2WeaponInstances7, 0, sizeof(g2WeaponInstances7));//[Option2]
	memset(g2WeaponInstances8, 0, sizeof(g2WeaponInstances8));//[Option2DualPistols]
	memset(g2WeaponInstances9, 0, sizeof(g2WeaponInstances9));//[Option2DualPistols]
	memset(g2WeaponInstances10, 0, sizeof(g2WeaponInstances10));//[Option2DualPistols]
	memset(g2WeaponInstances11, 0, sizeof(g2WeaponInstances11));//[Option2DualPistols]
	memset(g2WeaponInstances12, 0, sizeof(g2WeaponInstances12));//[Option2DualPistols]
	memset(g2HolsterWeaponInstances, 0, sizeof(g2HolsterWeaponInstances));
	memset(g2HolsterWeaponInstances2, 0, sizeof(g2HolsterWeaponInstances2));
	memset(g2HolsterWeaponInstances3, 0, sizeof(g2HolsterWeaponInstances3));
	memset(g2HolsterWeaponInstances4, 0, sizeof(g2HolsterWeaponInstances4));
	memset(g2HolsterWeaponInstances5, 0, sizeof(g2HolsterWeaponInstances5));
	memset(g2HolsterWeaponInstances6, 0, sizeof(g2HolsterWeaponInstances6));
	memset(g2HolsterWeaponInstances7, 0, sizeof(g2HolsterWeaponInstances7));
	memset(g2HolsterWeaponInstances8, 0, sizeof(g2HolsterWeaponInstances8));
	memset(g2HolsterWeaponInstances9, 0, sizeof(g2HolsterWeaponInstances9));
	memset(g2HolsterWeaponInstances10, 0, sizeof(g2HolsterWeaponInstances10));
	memset(g2HolsterWeaponInstances11, 0, sizeof(g2HolsterWeaponInstances11));
	memset(g2HolsterWeaponInstances12, 0, sizeof(g2HolsterWeaponInstances12));
	for ( item = bg_itemlist + 1 ; item->classname ; item++ ) 
	{
		if ( item->giType == IT_WEAPON )
		{
			assert(item->giTag < MAX_WEAPONS);

			// initialise model
			trap_G2API_InitGhoul2Model(&g2WeaponInstances[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			//[VisualWeapons]
			//init holster models at the same time.
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances[item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			//[/VisualWeapons]
//			trap_G2API_InitGhoul2Model(&g2WeaponInstances[i], item->world_model[0],G_ModelIndex( item->world_model[0] ) , 0, 0, 0, 0);
			if (g2WeaponInstances[/*i*/item->giTag])
			{
				// indicate we will be bolted to model 0 (ie the player) on bolt 0 (always the right hand) when we get copied
				trap_G2API_SetBoltInfo(g2WeaponInstances[/*i*/item->giTag], 0, 0);
				// now set up the gun bolt on it
				if (item->giTag == WP_SABER)
				{
					trap_G2API_AddBolt(g2WeaponInstances[/*i*/item->giTag], 0, "*blade1");
				}
				else
				{
					trap_G2API_AddBolt(g2WeaponInstances[/*i*/item->giTag], 0, "*flash");
				}
				i++;
			}
			
			//[DualPistols]
			trap_G2API_InitGhoul2Model(&g2WeaponInstances2[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances2[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
//			trap_G2API_InitGhoul2Model(&g2WeaponInstances2[i], item->world_model[0],G_ModelIndex( item->world_model[0] ) , 0, 0, 0, 0);
			if (g2WeaponInstances2[/*i*/item->giTag])
			{
				// indicate we will be bolted to model 0 (ie the player) on bolt 0 (always the right hand) when we get copied
				//WeaponMod FIXME ? : c bien 1?
				trap_G2API_SetBoltInfo(g2WeaponInstances2[/*i*/item->giTag], 0, 1);
				// now set up the gun bolt on it
				if (item->giTag == WP_SABER)
				{
					trap_G2API_AddBolt(g2WeaponInstances2[/*i*/item->giTag], 0, "*blade1");
				}
				else
				{
					trap_G2API_AddBolt(g2WeaponInstances2[/*i*/item->giTag], 0, "*flash");
				}
			}
			//[/DualPistols]

			#define PISTOL2_MODEL "models/weapons2/dh-17/dh-17_w.glm"
			#define BLASTER2_MODEL "models/weapons2/a280/a280_w.glm"
			#define DISRUPTOR2_MODEL "models/weapons2/DLT20a/dlt20a_w.glm"
			#define BOWCASTER2_MODEL "models/weapons2/ee-3/ee-3_w.glm"
			#define REPEATER2_MODEL "models/weapons2/dlt-18_repeater/dlt-18_repeater_w.glm"
			#define DEMP22_MODEL "models/weapons2/beamRIFLE/c_rifle_w.glm"
			#define FLECHETTE2_MODEL "models/weapons/Bryar_Rifle/model.glm"
			#define CONCUSSION2_MODEL "models/weapons/LJ-70_ConcRifle/model.glm"
			#define ROCKETS2_MODEL "models/weapons2/MiniMag_launcher/launcher_w.glm"
			#define THERMAL2_MODEL "models/weapons2/plasma/plasma_w.glm"
			#define OLD2_MODEL "models/weapons2/s5_heavy_pistol/s5_pistol_w.glm"
			//Option1
			// initialise model

			if (item->giTag == WP_BRYAR_PISTOL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances3[/*i*/item->giTag], PISTOL2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances3[/*i*/item->giTag], PISTOL2_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BLASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances3[/*i*/item->giTag], BLASTER2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances3[/*i*/item->giTag], BLASTER2_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DISRUPTOR)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances3[/*i*/item->giTag], DISRUPTOR2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances3[/*i*/item->giTag], DISRUPTOR2_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BOWCASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances3[/*i*/item->giTag], BOWCASTER2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances3[/*i*/item->giTag], BOWCASTER2_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_REPEATER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances3[/*i*/item->giTag], REPEATER2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances3[/*i*/item->giTag], REPEATER2_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DEMP2)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances3[/*i*/item->giTag], DEMP22_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances3[/*i*/item->giTag], DEMP22_MODEL, 0, 0, 0, 0, 0);
			}				
			else if (item->giTag == WP_FLECHETTE)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances3[/*i*/item->giTag], FLECHETTE2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances3[/*i*/item->giTag], FLECHETTE2_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_CONCUSSION)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances3[/*i*/item->giTag], CONCUSSION2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances3[/*i*/item->giTag], CONCUSSION2_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_ROCKET_LAUNCHER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances3[/*i*/item->giTag], ROCKETS2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances3[/*i*/item->giTag], ROCKETS2_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_THERMAL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances3[/*i*/item->giTag], THERMAL2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances3[/*i*/item->giTag], THERMAL2_MODEL, 0, 0, 0, 0, 0);
			}			
			else if (item->giTag == WP_BRYAR_OLD)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances3[/*i*/item->giTag], OLD2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances3[/*i*/item->giTag], OLD2_MODEL, 0, 0, 0, 0, 0);
			}			
			else
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances3[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances3[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			}
			//[VisualWeapons]
			//[/VisualWeapons]
//			trap_G2API_InitGhoul2Model(&g2WeaponInstances[i], item->world_model[0],G_ModelIndex( item->world_model[0] ) , 0, 0, 0, 0);
			if (g2WeaponInstances3[/*i*/item->giTag])
			{
				// indicate we will be bolted to model 0 (ie the player) on bolt 0 (always the right hand) when we get copied
				trap_G2API_SetBoltInfo(g2WeaponInstances3[/*i*/item->giTag], 0, 0);
				// now set up the gun bolt on it
				if (item->giTag == WP_SABER)
				{
					trap_G2API_AddBolt(g2WeaponInstances3[/*i*/item->giTag], 0, "*blade1");
				}
				else
				{
					trap_G2API_AddBolt(g2WeaponInstances3[/*i*/item->giTag], 0, "*flash");
				}
				i++;
			}
			
			//[Option1DualPistols]

			if (item->giTag == WP_BRYAR_PISTOL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances4[/*i*/item->giTag], PISTOL2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances4[/*i*/item->giTag], PISTOL2_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BLASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances4[/*i*/item->giTag], BLASTER2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances4[/*i*/item->giTag], BLASTER2_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_DISRUPTOR)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances4[/*i*/item->giTag], DISRUPTOR2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances4[/*i*/item->giTag], DISRUPTOR2_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BOWCASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances4[/*i*/item->giTag], BOWCASTER2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances4[/*i*/item->giTag], BOWCASTER2_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_REPEATER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances4[/*i*/item->giTag], REPEATER2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances4[/*i*/item->giTag], REPEATER2_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_DEMP2)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances4[/*i*/item->giTag], DEMP22_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances4[/*i*/item->giTag], DEMP22_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_FLECHETTE)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances4[/*i*/item->giTag], FLECHETTE2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances4[/*i*/item->giTag], FLECHETTE2_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_CONCUSSION)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances4[/*i*/item->giTag], CONCUSSION2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances4[/*i*/item->giTag], CONCUSSION2_MODEL, 0, 0, 0, 0, 0);
			}		
			else if (item->giTag == WP_ROCKET_LAUNCHER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances4[/*i*/item->giTag], ROCKETS2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances4[/*i*/item->giTag], ROCKETS2_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_THERMAL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances4[/*i*/item->giTag], THERMAL2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances4[/*i*/item->giTag], THERMAL2_MODEL, 0, 0, 0, 0, 0);
			}			
			else if (item->giTag == WP_BRYAR_OLD)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances4[/*i*/item->giTag], OLD2_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances4[/*i*/item->giTag], OLD2_MODEL, 0, 0, 0, 0, 0);
			}				
			else
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances4[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances4[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			}
//			trap_G2API_InitGhoul2Model(&g2WeaponInstances2[i], item->world_model[0],G_ModelIndex( item->world_model[0] ) , 0, 0, 0, 0);
			if (g2WeaponInstances4[/*i*/item->giTag])
			{
				// indicate we will be bolted to model 0 (ie the player) on bolt 0 (always the right hand) when we get copied
				//WeaponMod FIXME ? : c bien 1?
				trap_G2API_SetBoltInfo(g2WeaponInstances4[/*i*/item->giTag], 0, 1);
				// now set up the gun bolt on it
				if (item->giTag == WP_SABER)
				{
					trap_G2API_AddBolt(g2WeaponInstances4[/*i*/item->giTag], 0, "*blade1");
				}
				else
				{
					trap_G2API_AddBolt(g2WeaponInstances4[/*i*/item->giTag], 0, "*flash");
				}
			}
			//[/Option1DualPistols]


			#define PISTOL3_MODEL "models/weapons2/dc-17/dc-17_w.glm"
			#define BLASTER3_MODEL "models/weapons2/dc-15s/blaster_w.glm"
			#define DISRUPTOR3_MODEL "models/weapons2/clone_disruptor/clone_disruptor_w.glm"
			#define BOWCASTER3_MODEL "models/weapons2/wbowcaster/wbowcaster1.glm"
			#define REPEATER3_MODEL "models/weapons2/dc-15a/dc-15a_w.glm"
			#define DEMP23_MODEL "models/weapons2/dc-17p/demp2_w.glm"
			#define FLECHETTE3_MODEL "models/weapons/DoubleBarrel_ArrayGun/model.glm"
			#define CONCUSSION3_MODEL "models/weapons/PulseCannon/model.glm"
			#define ROCKETS3_MODEL "models/weapons2/cw_launcher/cw_launcher_w.glm"
			#define THERMAL3_MODEL "models/weapons2/fraggrenade/thermal_w.glm"
			#define OLD3_MODEL "models/weapons2/sc-10_holdout/sc-10_holdout_w.glm"
			//Option2
			// initialise model

			if (item->giTag == WP_BRYAR_PISTOL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances5[/*i*/item->giTag], PISTOL3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances5[/*i*/item->giTag], PISTOL3_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BLASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances5[/*i*/item->giTag], BLASTER3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances5[/*i*/item->giTag], BLASTER3_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DISRUPTOR)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances5[/*i*/item->giTag], DISRUPTOR3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances5[/*i*/item->giTag], DISRUPTOR3_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BOWCASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances5[/*i*/item->giTag], BOWCASTER3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances5[/*i*/item->giTag], BOWCASTER3_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_REPEATER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances5[/*i*/item->giTag], REPEATER3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances5[/*i*/item->giTag], REPEATER3_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_DEMP2)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances5[/*i*/item->giTag], DEMP23_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances5[/*i*/item->giTag], DEMP23_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_FLECHETTE)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances5[/*i*/item->giTag], FLECHETTE3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances5[/*i*/item->giTag], FLECHETTE3_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_CONCUSSION)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances5[/*i*/item->giTag], CONCUSSION3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances5[/*i*/item->giTag], CONCUSSION3_MODEL, 0, 0, 0, 0, 0);
			}		
			else if (item->giTag == WP_ROCKET_LAUNCHER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances5[/*i*/item->giTag], ROCKETS3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances5[/*i*/item->giTag], ROCKETS3_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_THERMAL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances5[/*i*/item->giTag], THERMAL3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances5[/*i*/item->giTag], THERMAL3_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BRYAR_OLD)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances5[/*i*/item->giTag], OLD3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances5[/*i*/item->giTag], OLD3_MODEL, 0, 0, 0, 0, 0);
			}			
			else
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances5[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances5[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			}
			//[VisualWeapons]
			//[/VisualWeapons]
//			trap_G2API_InitGhoul2Model(&g2WeaponInstances[i], item->world_model[0],G_ModelIndex( item->world_model[0] ) , 0, 0, 0, 0);
			if (g2WeaponInstances5[/*i*/item->giTag])
			{
				// indicate we will be bolted to model 0 (ie the player) on bolt 0 (always the right hand) when we get copied
				trap_G2API_SetBoltInfo(g2WeaponInstances5[/*i*/item->giTag], 0, 0);
				// now set up the gun bolt on it
				if (item->giTag == WP_SABER)
				{
					trap_G2API_AddBolt(g2WeaponInstances5[/*i*/item->giTag], 0, "*blade1");
				}
				else
				{
					trap_G2API_AddBolt(g2WeaponInstances5[/*i*/item->giTag], 0, "*flash");
				}
				i++;
			}
			
			//[Option2DualPistols]

			if (item->giTag == WP_BRYAR_PISTOL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances6[/*i*/item->giTag], PISTOL3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances6[/*i*/item->giTag], PISTOL3_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_BLASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances6[/*i*/item->giTag], BLASTER3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances6[/*i*/item->giTag], BLASTER3_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DISRUPTOR)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances6[/*i*/item->giTag], DISRUPTOR3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances6[/*i*/item->giTag], DISRUPTOR3_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BOWCASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances6[/*i*/item->giTag], BOWCASTER3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances6[/*i*/item->giTag], BOWCASTER3_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_REPEATER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances6[/*i*/item->giTag], REPEATER3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances6[/*i*/item->giTag], REPEATER3_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DEMP2)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances6[/*i*/item->giTag], DEMP23_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances6[/*i*/item->giTag], DEMP23_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_FLECHETTE)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances6[/*i*/item->giTag], FLECHETTE3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances6[/*i*/item->giTag], FLECHETTE3_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_CONCUSSION)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances6[/*i*/item->giTag], CONCUSSION3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances6[/*i*/item->giTag], CONCUSSION3_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_ROCKET_LAUNCHER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances6[/*i*/item->giTag], ROCKETS3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances6[/*i*/item->giTag], ROCKETS3_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_THERMAL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances6[/*i*/item->giTag], THERMAL3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances6[/*i*/item->giTag], THERMAL3_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BRYAR_OLD)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances6[/*i*/item->giTag], OLD3_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances6[/*i*/item->giTag], OLD3_MODEL, 0, 0, 0, 0, 0);
			}				
			else
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances6[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances6[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			}
//			trap_G2API_InitGhoul2Model(&g2WeaponInstances2[i], item->world_model[0],G_ModelIndex( item->world_model[0] ) , 0, 0, 0, 0);
			if (g2WeaponInstances6[/*i*/item->giTag])
			{
				// indicate we will be bolted to model 0 (ie the player) on bolt 0 (always the right hand) when we get copied
				//WeaponMod FIXME ? : c bien 1?
				trap_G2API_SetBoltInfo(g2WeaponInstances6[/*i*/item->giTag], 0, 1);
				// now set up the gun bolt on it
				if (item->giTag == WP_SABER)
				{
					trap_G2API_AddBolt(g2WeaponInstances6[/*i*/item->giTag], 0, "*blade1");
				}
				else
				{
					trap_G2API_AddBolt(g2WeaponInstances6[/*i*/item->giTag], 0, "*flash");
				}
			}
			//[/Option2DualPistols]





			#define PISTOL4_MODEL "models/weapons2/westar_if/blaster_pistol_w.glm"
			#define BLASTER4_MODEL "models/weapons2/sad_e5/blaster_w.glm"
			#define DISRUPTOR4_MODEL "models/weapons2/proj_rifle/proj_rifle_w.glm"
			#define BOWCASTER4_MODEL "models/weapons2/canderous_blaster/cand_blaster_w.glm"
			#define REPEATER4_MODEL "models/weapons2/t-21/t-21_w.glm"
			#define DEMP24_MODEL "models/weapons2/CR-24_flamerifle/rifle_w.glm"
			#define FLECHETTE4_MODEL "models/weapons/ACP_ArrayGun/model.glm"
			#define CONCUSSION4_MODEL "models/weapons2/geonosian/sonicrifle.glm"
			#define ROCKETS4_MODEL "models/weapons2/e60r_launcher/e60r_launcher_w.glm"
			#define THERMAL4_MODEL "models/weapons2/V-59_Concussion/V-59_conc_w.glm"
			#define OLD4_MODEL "models/weapons2/noweap/noweap.glm"
			//Option3
			// initialise model
			if (item->giTag == WP_BRYAR_PISTOL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances7[/*i*/item->giTag], PISTOL4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances7[/*i*/item->giTag], PISTOL4_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_BLASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances7[/*i*/item->giTag], BLASTER4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances7[/*i*/item->giTag], BLASTER4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DISRUPTOR)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances7[/*i*/item->giTag], DISRUPTOR4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances7[/*i*/item->giTag], DISRUPTOR4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BOWCASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances7[/*i*/item->giTag], BOWCASTER4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances7[/*i*/item->giTag], BOWCASTER4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_REPEATER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances7[/*i*/item->giTag], REPEATER4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances7[/*i*/item->giTag], REPEATER4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DEMP2)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances7[/*i*/item->giTag], DEMP24_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances7[/*i*/item->giTag], DEMP24_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_FLECHETTE)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances7[/*i*/item->giTag], FLECHETTE4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances7[/*i*/item->giTag], FLECHETTE4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_CONCUSSION)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances7[/*i*/item->giTag], CONCUSSION4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances7[/*i*/item->giTag], CONCUSSION4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_ROCKET_LAUNCHER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances7[/*i*/item->giTag], ROCKETS4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances7[/*i*/item->giTag], ROCKETS4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_THERMAL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances7[/*i*/item->giTag], THERMAL4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances7[/*i*/item->giTag], THERMAL4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BRYAR_OLD)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances7[/*i*/item->giTag], OLD4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances7[/*i*/item->giTag], OLD4_MODEL, 0, 0, 0, 0, 0);
			}
			else
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances7[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances7[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			}
			//[VisualWeapons]
			//[/VisualWeapons]
//			trap_G2API_InitGhoul2Model(&g2WeaponInstances[i], item->world_model[0],G_ModelIndex( item->world_model[0] ) , 0, 0, 0, 0);
			if (g2WeaponInstances7[/*i*/item->giTag])
			{
				// indicate we will be bolted to model 0 (ie the player) on bolt 0 (always the right hand) when we get copied
				trap_G2API_SetBoltInfo(g2WeaponInstances7[/*i*/item->giTag], 0, 0);
				// now set up the gun bolt on it
				if (item->giTag == WP_SABER)
				{
					trap_G2API_AddBolt(g2WeaponInstances7[/*i*/item->giTag], 0, "*blade1");
				}
				else
				{
					trap_G2API_AddBolt(g2WeaponInstances7[/*i*/item->giTag], 0, "*flash");
				}
				i++;
			}
			
			//[Option3DualPistols]
			if (item->giTag == WP_BRYAR_PISTOL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances8[/*i*/item->giTag], PISTOL4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances8[/*i*/item->giTag], PISTOL4_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_BLASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances8[/*i*/item->giTag], BLASTER4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances8[/*i*/item->giTag], BLASTER4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DISRUPTOR)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances8[/*i*/item->giTag], DISRUPTOR4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances8[/*i*/item->giTag], DISRUPTOR4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BOWCASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances8[/*i*/item->giTag], BOWCASTER4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances8[/*i*/item->giTag], BOWCASTER4_MODEL, 0, 0, 0, 0, 0);
			}						
			else if (item->giTag == WP_REPEATER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances8[/*i*/item->giTag], REPEATER4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances8[/*i*/item->giTag], REPEATER4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DEMP2)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances8[/*i*/item->giTag], DEMP24_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances8[/*i*/item->giTag], DEMP24_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_FLECHETTE)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances8[/*i*/item->giTag], FLECHETTE4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances8[/*i*/item->giTag], FLECHETTE4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_CONCUSSION)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances8[/*i*/item->giTag], CONCUSSION4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances8[/*i*/item->giTag], CONCUSSION4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_ROCKET_LAUNCHER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances8[/*i*/item->giTag], ROCKETS4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances8[/*i*/item->giTag], ROCKETS4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_THERMAL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances8[/*i*/item->giTag], THERMAL4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances8[/*i*/item->giTag], THERMAL4_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BRYAR_OLD)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances8[/*i*/item->giTag], OLD4_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances8[/*i*/item->giTag], OLD4_MODEL, 0, 0, 0, 0, 0);
			}
			else
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances8[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances8[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			}
//			trap_G2API_InitGhoul2Model(&g2WeaponInstances2[i], item->world_model[0],G_ModelIndex( item->world_model[0] ) , 0, 0, 0, 0);
			if (g2WeaponInstances8[/*i*/item->giTag])
			{
				// indicate we will be bolted to model 0 (ie the player) on bolt 0 (always the right hand) when we get copied
				//WeaponMod FIXME ? : c bien 1?
				trap_G2API_SetBoltInfo(g2WeaponInstances8[/*i*/item->giTag], 0, 1);
				// now set up the gun bolt on it
				if (item->giTag == WP_SABER)
				{
					trap_G2API_AddBolt(g2WeaponInstances8[/*i*/item->giTag], 0, "*blade1");
				}
				else
				{
					trap_G2API_AddBolt(g2WeaponInstances8[/*i*/item->giTag], 0, "*flash");
				}
			}
			//[/Option3DualPistols]




			#define PISTOL5_MODEL "models/weapons2/Glie-44/blaster_pistol_w.glm"
			#define BLASTER5_MODEL "models/weapons2/EL-16/blaster_w.glm"
			#define DISRUPTOR5_MODEL "models/weapons2/tusken_rifle/tusken_rifle_w.glm"
			#define BOWCASTER5_MODEL "models/weapons/Bowcaster_heavy/model.glm"
			#define REPEATER5_MODEL "models/weapons2/dc-17m/dc-17m_w.glm"
			#define DEMP25_MODEL "models/weapons2/CR-25_icerifle/rifle_w.glm"
			#define FLECHETTE5_MODEL "models/weapons2/CR-1_cannon/rifle_w.glm"
			#define CONCUSSION5_MODEL "models/weapons2/z6_rotary/model.glm"
			#define ROCKETS5_MODEL "models/weapons/Packered_MortarGun/model.glm"
			#define THERMAL5_MODEL "models/weapons2/sonic_detonator/sonic_det_w.glm"
			#define OLD5_MODEL "models/weapons2/noweap/noweap.glm"
			//Option4
			// initialise model
			if (item->giTag == WP_BRYAR_PISTOL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances9[/*i*/item->giTag], PISTOL5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances9[/*i*/item->giTag], PISTOL5_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_BLASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances9[/*i*/item->giTag], BLASTER5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances9[/*i*/item->giTag], BLASTER5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DISRUPTOR)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances9[/*i*/item->giTag], DISRUPTOR5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances9[/*i*/item->giTag], DISRUPTOR5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BOWCASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances9[/*i*/item->giTag], BOWCASTER5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances9[/*i*/item->giTag], BOWCASTER5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_REPEATER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances9[/*i*/item->giTag], REPEATER5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances9[/*i*/item->giTag], REPEATER5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DEMP2)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances9[/*i*/item->giTag], DEMP25_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances9[/*i*/item->giTag], DEMP25_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_FLECHETTE)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances9[/*i*/item->giTag], FLECHETTE5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances9[/*i*/item->giTag], FLECHETTE5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_CONCUSSION)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances9[/*i*/item->giTag], CONCUSSION5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances9[/*i*/item->giTag], CONCUSSION5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_ROCKET_LAUNCHER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances9[/*i*/item->giTag], ROCKETS5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances9[/*i*/item->giTag], ROCKETS5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_THERMAL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances9[/*i*/item->giTag], THERMAL5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances9[/*i*/item->giTag], THERMAL5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BRYAR_OLD)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances9[/*i*/item->giTag], OLD5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances9[/*i*/item->giTag], OLD5_MODEL, 0, 0, 0, 0, 0);
			}
			else
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances9[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances9[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			}
			//[VisualWeapons]
			//[/VisualWeapons]
//			trap_G2API_InitGhoul2Model(&g2WeaponInstances[i], item->world_model[0],G_ModelIndex( item->world_model[0] ) , 0, 0, 0, 0);
			if (g2WeaponInstances9[/*i*/item->giTag])
			{
				// indicate we will be bolted to model 0 (ie the player) on bolt 0 (always the right hand) when we get copied
				trap_G2API_SetBoltInfo(g2WeaponInstances9[/*i*/item->giTag], 0, 0);
				// now set up the gun bolt on it
				if (item->giTag == WP_SABER)
				{
					trap_G2API_AddBolt(g2WeaponInstances9[/*i*/item->giTag], 0, "*blade1");
				}
				else
				{
					trap_G2API_AddBolt(g2WeaponInstances9[/*i*/item->giTag], 0, "*flash");
				}
				i++;
			}
			
			//[Option4DualPistols]
			if (item->giTag == WP_BRYAR_PISTOL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances10[/*i*/item->giTag], PISTOL5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances10[/*i*/item->giTag], PISTOL5_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_BLASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances10[/*i*/item->giTag], BLASTER5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances10[/*i*/item->giTag], BLASTER5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DISRUPTOR)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances10[/*i*/item->giTag], DISRUPTOR5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances10[/*i*/item->giTag], DISRUPTOR5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BOWCASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances10[/*i*/item->giTag], BOWCASTER5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances10[/*i*/item->giTag], BOWCASTER5_MODEL, 0, 0, 0, 0, 0);
			}						
			else if (item->giTag == WP_REPEATER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances10[/*i*/item->giTag], REPEATER5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances10[/*i*/item->giTag], REPEATER5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DEMP2)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances10[/*i*/item->giTag], DEMP25_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances10[/*i*/item->giTag], DEMP25_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_FLECHETTE)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances10[/*i*/item->giTag], FLECHETTE5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances10[/*i*/item->giTag], FLECHETTE5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_CONCUSSION)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances10[/*i*/item->giTag], CONCUSSION5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances10[/*i*/item->giTag], CONCUSSION5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_ROCKET_LAUNCHER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances10[/*i*/item->giTag], ROCKETS5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances10[/*i*/item->giTag], ROCKETS5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_THERMAL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances10[/*i*/item->giTag], THERMAL5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances10[/*i*/item->giTag], THERMAL5_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BRYAR_OLD)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances10[/*i*/item->giTag], OLD5_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances10[/*i*/item->giTag], OLD5_MODEL, 0, 0, 0, 0, 0);
			}
			else
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances10[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances10[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			}
//			trap_G2API_InitGhoul2Model(&g2WeaponInstances2[i], item->world_model[0],G_ModelIndex( item->world_model[0] ) , 0, 0, 0, 0);
			if (g2WeaponInstances10[/*i*/item->giTag])
			{
				// indicate we will be bolted to model 0 (ie the player) on bolt 0 (always the right hand) when we get copied
				//WeaponMod FIXME ? : c bien 1?
				trap_G2API_SetBoltInfo(g2WeaponInstances10[/*i*/item->giTag], 0, 1);
				// now set up the gun bolt on it
				if (item->giTag == WP_SABER)
				{
					trap_G2API_AddBolt(g2WeaponInstances10[/*i*/item->giTag], 0, "*blade1");
				}
				else
				{
					trap_G2API_AddBolt(g2WeaponInstances10[/*i*/item->giTag], 0, "*flash");
				}
			}
			//[/Option4DualPistols]


			#define PISTOL6_MODEL "models/weapons2/SE-44C/blaster_pistol_w.glm"
			#define BLASTER6_MODEL "models/weapons2/f11d_blaster/model.glm"
			#define DISRUPTOR6_MODEL "models/weapons2/psg/disruptor_w.glm"
			#define BOWCASTER6_MODEL "models/weapons2/STCompRifle/bowcaster_w.glm"
			#define REPEATER6_MODEL "models/weapons2/FWMB-10/heavy_repeater_w.glm"
			#define DEMP26_MODEL "models/weapons/CarboniteRifle/model.glm"
			#define FLECHETTE6_MODEL "models/weapons2/junglerifle/c_rifle_w.glm"
			#define CONCUSSION6_MODEL "models/weapons2/minigun/minigun_w.glm"
			#define ROCKETS6_MODEL "models/weapons/Packered_MortarGun/model.glm"
			#define THERMAL6_MODEL "models/weapons2/Stormi_TD/stormiTD_w.glm"
			#define OLD6_MODEL "models/weapons2/concussion_new/c_rifle_w.glm"
			//Option5
			// initialise model
			if (item->giTag == WP_BRYAR_PISTOL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances11[/*i*/item->giTag], PISTOL6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances11[/*i*/item->giTag], PISTOL6_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_BLASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances11[/*i*/item->giTag], BLASTER6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances11[/*i*/item->giTag], BLASTER6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DISRUPTOR)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances11[/*i*/item->giTag], DISRUPTOR6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances11[/*i*/item->giTag], DISRUPTOR6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BOWCASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances11[/*i*/item->giTag], BOWCASTER6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances11[/*i*/item->giTag], BOWCASTER6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_REPEATER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances11[/*i*/item->giTag], REPEATER6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances11[/*i*/item->giTag], REPEATER6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DEMP2)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances11[/*i*/item->giTag], DEMP26_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances11[/*i*/item->giTag], DEMP26_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_FLECHETTE)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances11[/*i*/item->giTag], FLECHETTE6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances11[/*i*/item->giTag], FLECHETTE6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_CONCUSSION)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances11[/*i*/item->giTag], CONCUSSION6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances11[/*i*/item->giTag], CONCUSSION6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_ROCKET_LAUNCHER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances11[/*i*/item->giTag], ROCKETS6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances11[/*i*/item->giTag], ROCKETS6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_THERMAL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances11[/*i*/item->giTag], THERMAL6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances11[/*i*/item->giTag], THERMAL6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BRYAR_OLD)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances11[/*i*/item->giTag], OLD6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances11[/*i*/item->giTag], OLD6_MODEL, 0, 0, 0, 0, 0);
			}
			else
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances11[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances11[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			}
			//[VisualWeapons]
			//[/VisualWeapons]
//			trap_G2API_InitGhoul2Model(&g2WeaponInstances[i], item->world_model[0],G_ModelIndex( item->world_model[0] ) , 0, 0, 0, 0);
			if (g2WeaponInstances11[/*i*/item->giTag])
			{
				// indicate we will be bolted to model 0 (ie the player) on bolt 0 (always the right hand) when we get copied
				trap_G2API_SetBoltInfo(g2WeaponInstances11[/*i*/item->giTag], 0, 0);
				// now set up the gun bolt on it
				if (item->giTag == WP_SABER)
				{
					trap_G2API_AddBolt(g2WeaponInstances11[/*i*/item->giTag], 0, "*blade1");
				}
				else
				{
					trap_G2API_AddBolt(g2WeaponInstances11[/*i*/item->giTag], 0, "*flash");
				}
				i++;
			}
			
			//[Option5DualPistols]
			if (item->giTag == WP_BRYAR_PISTOL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances12[/*i*/item->giTag], PISTOL6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances12[/*i*/item->giTag], PISTOL6_MODEL, 0, 0, 0, 0, 0);
			}	
			else if (item->giTag == WP_BLASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances12[/*i*/item->giTag], BLASTER6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances12[/*i*/item->giTag], BLASTER6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DISRUPTOR)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances12[/*i*/item->giTag], DISRUPTOR6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances12[/*i*/item->giTag], DISRUPTOR6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BOWCASTER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances12[/*i*/item->giTag], BOWCASTER6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances12[/*i*/item->giTag], BOWCASTER6_MODEL, 0, 0, 0, 0, 0);
			}						
			else if (item->giTag == WP_REPEATER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances12[/*i*/item->giTag], REPEATER6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances12[/*i*/item->giTag], REPEATER6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_DEMP2)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances12[/*i*/item->giTag], DEMP26_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances12[/*i*/item->giTag], DEMP26_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_FLECHETTE)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances12[/*i*/item->giTag], FLECHETTE6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances12[/*i*/item->giTag], FLECHETTE6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_CONCUSSION)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances12[/*i*/item->giTag], CONCUSSION6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances12[/*i*/item->giTag], CONCUSSION6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_ROCKET_LAUNCHER)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances12[/*i*/item->giTag], ROCKETS6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances12[/*i*/item->giTag], ROCKETS6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_THERMAL)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances12[/*i*/item->giTag], THERMAL6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances12[/*i*/item->giTag], THERMAL6_MODEL, 0, 0, 0, 0, 0);
			}
			else if (item->giTag == WP_BRYAR_OLD)
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances12[/*i*/item->giTag], OLD6_MODEL, 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances12[/*i*/item->giTag], OLD6_MODEL, 0, 0, 0, 0, 0);
			}
			else
			{
			trap_G2API_InitGhoul2Model(&g2WeaponInstances12[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			trap_G2API_InitGhoul2Model(&g2HolsterWeaponInstances12[/*i*/item->giTag], item->world_model[0], 0, 0, 0, 0, 0);
			}
//			trap_G2API_InitGhoul2Model(&g2WeaponInstances2[i], item->world_model[0],G_ModelIndex( item->world_model[0] ) , 0, 0, 0, 0);
			if (g2WeaponInstances12[/*i*/item->giTag])
			{
				// indicate we will be bolted to model 0 (ie the player) on bolt 0 (always the right hand) when we get copied
				//WeaponMod FIXME ? : c bien 1?
				trap_G2API_SetBoltInfo(g2WeaponInstances12[/*i*/item->giTag], 0, 1);
				// now set up the gun bolt on it
				if (item->giTag == WP_SABER)
				{
					trap_G2API_AddBolt(g2WeaponInstances12[/*i*/item->giTag], 0, "*blade1");
				}
				else
				{
					trap_G2API_AddBolt(g2WeaponInstances12[/*i*/item->giTag], 0, "*flash");
				}
			}
			//[/Option4DualPistols]







			i++;

			if (i == MAX_WEAPONS)
			{
				assert(0);	
				break;
			}
			
		}
	}
}

// clean out any g2 models we instanciated for copying purposes
void CG_ShutDownG2Weapons(void)
{
	int i;
	for (i=0; i<MAX_WEAPONS; i++)
	{
		trap_G2API_CleanGhoul2Models(&g2WeaponInstances[i]);
		//[VisualWeapons]
		trap_G2API_CleanGhoul2Models(&g2HolsterWeaponInstances[i]);
		trap_G2API_CleanGhoul2Models(&g2HolsterWeaponInstances2[i]);
		trap_G2API_CleanGhoul2Models(&g2HolsterWeaponInstances3[i]);
		trap_G2API_CleanGhoul2Models(&g2HolsterWeaponInstances4[i]);
		trap_G2API_CleanGhoul2Models(&g2HolsterWeaponInstances5[i]);
		trap_G2API_CleanGhoul2Models(&g2HolsterWeaponInstances6[i]);
		trap_G2API_CleanGhoul2Models(&g2HolsterWeaponInstances7[i]);
		trap_G2API_CleanGhoul2Models(&g2HolsterWeaponInstances8[i]);
		trap_G2API_CleanGhoul2Models(&g2HolsterWeaponInstances9[i]);
		trap_G2API_CleanGhoul2Models(&g2HolsterWeaponInstances10[i]);
		trap_G2API_CleanGhoul2Models(&g2HolsterWeaponInstances11[i]);
		trap_G2API_CleanGhoul2Models(&g2HolsterWeaponInstances12[i]);
		//[/VisualWeapons]
		trap_G2API_CleanGhoul2Models(&g2WeaponInstances2[i]);//[DualPistols]
		trap_G2API_CleanGhoul2Models(&g2WeaponInstances3[i]);//[Option1]
		trap_G2API_CleanGhoul2Models(&g2WeaponInstances4[i]);//[Option1DualPistols]
		trap_G2API_CleanGhoul2Models(&g2WeaponInstances5[i]);//[Option2]
		trap_G2API_CleanGhoul2Models(&g2WeaponInstances6[i]);//[Option2DualPistols]
		trap_G2API_CleanGhoul2Models(&g2WeaponInstances7[i]);//[Option3]
		trap_G2API_CleanGhoul2Models(&g2WeaponInstances8[i]);//[Option3DualPistols]
		trap_G2API_CleanGhoul2Models(&g2WeaponInstances9[i]);//[Option3]
		trap_G2API_CleanGhoul2Models(&g2WeaponInstances10[i]);//[Option3DualPistols]
		trap_G2API_CleanGhoul2Models(&g2WeaponInstances11[i]);//[Option3]
		trap_G2API_CleanGhoul2Models(&g2WeaponInstances12[i]);//[Option3DualPistols]
	}
}

static void *CG_G2WeaponInstanceForFlags(int weapon, int optionFlags, qboolean secondWeapon)
{
	void *selected = NULL;
	void *fallback = NULL;

	if (weapon <= WP_NONE || weapon >= MAX_WEAPONS)
	{
		return NULL;
	}

	/*
	 * Make variant selection atomic.  During weapon switching the correct
	 * option flags can arrive before this weapon has been registered locally.
	 * If we simply fall back to the base instance in that case, the player sees
	 * a base/intermediate model for a frame until hovering/selection registers
	 * the variant.  Ensure the weapon is registered before choosing/falling back.
	 */
	CG_RegisterWeapon(weapon);

	if (secondWeapon)
	{
		fallback = g2WeaponInstances2[weapon] ? g2WeaponInstances2[weapon] : g2WeaponInstances[weapon];

		if (optionFlags & EF2_WP_OPTION_6) selected = g2WeaponInstances12[weapon];
		else if (optionFlags & EF2_WP_OPTION_5) selected = g2WeaponInstances10[weapon];
		else if (optionFlags & EF2_WP_OPTION_4) selected = g2WeaponInstances8[weapon];
		else if (optionFlags & EF2_WP_OPTION_3) selected = g2WeaponInstances6[weapon];
		else if (optionFlags & EF2_WP_OPTION_2) selected = g2WeaponInstances4[weapon];
		else selected = g2WeaponInstances2[weapon];
	}
	else
	{
		fallback = g2WeaponInstances[weapon];

		if (optionFlags & EF2_WP_OPTION_6) selected = g2WeaponInstances11[weapon];
		else if (optionFlags & EF2_WP_OPTION_5) selected = g2WeaponInstances9[weapon];
		else if (optionFlags & EF2_WP_OPTION_4) selected = g2WeaponInstances7[weapon];
		else if (optionFlags & EF2_WP_OPTION_3) selected = g2WeaponInstances5[weapon];
		else if (optionFlags & EF2_WP_OPTION_2) selected = g2WeaponInstances3[weapon];
		else selected = g2WeaponInstances[weapon];
	}

	return selected ? selected : fallback;
}

void *CG_G2WeaponInstance(centity_t *cent, int weapon)
{
	clientInfo_t *ci = NULL;
	int optionFlags;

	optionFlags = CG_RememberedWeaponOptionFlags(cent, weapon);

	if (weapon != WP_SABER)
	{
		return CG_G2WeaponInstanceForFlags(weapon, optionFlags, qfalse);
	}

	if (!cent || (cent->currentState.eType != ET_PLAYER && cent->currentState.eType != ET_NPC))
	{
		return CG_G2WeaponInstanceForFlags(weapon, optionFlags, qfalse);
	}

	if (cent->currentState.eType == ET_NPC)
	{
		ci = cent->npcClient;
	}
	else if ( cent->currentState.number >= 0 && cent->currentState.number < MAX_CLIENTS )
	{
		ci = &cgs.clientinfo[cent->currentState.number];
	}

	if (ci && ci->saber[0].model[0] && ci->ghoul2Weapons[0])
	{
		return ci->ghoul2Weapons[0];
	}

	return CG_G2WeaponInstanceForFlags(weapon, optionFlags, qfalse);
}

//[DualPistols]
void *CG_G2WeaponInstance2(centity_t *cent, int weapon)
{
	clientInfo_t *ci = NULL;
	int optionFlags;

	optionFlags = CG_RememberedWeaponOptionFlags(cent, weapon);

	if (weapon != WP_SABER)
	{
		return CG_G2WeaponInstanceForFlags(weapon, optionFlags, qtrue);
	}

	if (!cent || (cent->currentState.eType != ET_PLAYER && cent->currentState.eType != ET_NPC))
	{
		return CG_G2WeaponInstanceForFlags(weapon, optionFlags, qtrue);
	}

	if (cent->currentState.eType == ET_NPC)
	{
		ci = cent->npcClient;
	}
	else if ( cent->currentState.number >= 0 && cent->currentState.number < MAX_CLIENTS )
	{
		ci = &cgs.clientinfo[cent->currentState.number];
	}

	if (ci && ci->saber[1].model[0] && ci->ghoul2Weapons[1])
	{
		return ci->ghoul2Weapons[1];
	}

	return CG_G2WeaponInstanceForFlags(weapon, optionFlags, qtrue);
}

//[/DualPistols]



//[VisualWeapons]
static void *CG_G2HolsterWeaponInstanceForFlags(int weapon, int optionFlags, qboolean secondWeapon)
{
	void *fallback;
	void *selected = NULL;

	if (weapon <= WP_NONE || weapon >= MAX_WEAPONS)
	{
		return NULL;
	}

	CG_RegisterWeapon(weapon);

	fallback = g2HolsterWeaponInstances[weapon];

	if (secondWeapon)
	{
		if (optionFlags & EF2_WP_OPTION_6)
		{
			selected = g2HolsterWeaponInstances12[weapon];
		}
		else if (optionFlags & EF2_WP_OPTION_5)
		{
			selected = g2HolsterWeaponInstances10[weapon];
		}
		else if (optionFlags & EF2_WP_OPTION_4)
		{
			selected = g2HolsterWeaponInstances8[weapon];
		}
		else if (optionFlags & EF2_WP_OPTION_3)
		{
			selected = g2HolsterWeaponInstances6[weapon];
		}
		else if (optionFlags & EF2_WP_OPTION_2)
		{
			selected = g2HolsterWeaponInstances4[weapon];
		}
		else
		{
			selected = g2HolsterWeaponInstances2[weapon];
		}
	}
	else
	{
		if (optionFlags & EF2_WP_OPTION_6)
		{
			selected = g2HolsterWeaponInstances11[weapon];
		}
		else if (optionFlags & EF2_WP_OPTION_5)
		{
			selected = g2HolsterWeaponInstances9[weapon];
		}
		else if (optionFlags & EF2_WP_OPTION_4)
		{
			selected = g2HolsterWeaponInstances7[weapon];
		}
		else if (optionFlags & EF2_WP_OPTION_3)
		{
			selected = g2HolsterWeaponInstances5[weapon];
		}
		else if (optionFlags & EF2_WP_OPTION_2)
		{
			selected = g2HolsterWeaponInstances3[weapon];
		}
		else
		{
			selected = g2HolsterWeaponInstances[weapon];
		}
	}

	return selected ? selected : fallback;
}

void *CG_G2HolsterWeaponInstance(centity_t *cent, int weapon, qboolean secondSaber)
{
	clientInfo_t *ci = NULL;
	int optionFlags = CG_RememberedWeaponOptionFlags(cent, weapon);

	if (weapon != WP_SABER)
	{
		return CG_G2HolsterWeaponInstanceForFlags(weapon, optionFlags, secondSaber);
	}

	if (!cent)
	{
		return CG_G2HolsterWeaponInstanceForFlags(weapon, optionFlags, secondSaber);
	}

	if (cent->currentState.eType != ET_PLAYER &&
		cent->currentState.eType != ET_NPC)
	{
		return CG_G2HolsterWeaponInstanceForFlags(weapon, optionFlags, secondSaber);
	}

	if (cent->currentState.eType == ET_NPC)
	{
		ci = cent->npcClient;
	}
	else if ( cent->currentState.number >= 0 && cent->currentState.number < MAX_CLIENTS )
	{
		ci = &cgs.clientinfo[cent->currentState.number];
	}

	if (!ci)
	{
		return CG_G2HolsterWeaponInstanceForFlags(weapon, optionFlags, secondSaber);
	}

	//Try to return the custom saber instance if we can.
	if(secondSaber)
	{//return secondSaber instance
		if (ci->saber[1].model[0] &&
			ci->ghoul2HolsterWeapons[1])
		{
			return ci->ghoul2HolsterWeapons[1];
		}
	}
	else
	{//return first saber instance
		if (ci->saber[0].model[0] &&
			ci->ghoul2HolsterWeapons[0])
		{
			return ci->ghoul2HolsterWeapons[0];
		}
	}

	//If no custom then just use the default/optioned holster instance.
	return CG_G2HolsterWeaponInstanceForFlags(weapon, optionFlags, secondSaber);
}
//[/VisualWeapons]


// what ghoul2 model do we want to copy ?
static void CG_CopyG2WeaponInstanceForDualState(centity_t *cent, int weaponNum, void *toGhoul2, qboolean dualWeapon)
{
	//rww - the -1 is because there is no "weapon" for WP_NONE
	assert(weaponNum < MAX_WEAPONS);
	if (CG_G2WeaponInstance(cent, weaponNum/*-1*/) )
	{
		if (weaponNum == WP_SABER)
		{
			clientInfo_t *ci = NULL;

			if (cent->currentState.eType == ET_NPC)
			{
				ci = cent->npcClient;
			}
			else if ( cent->currentState.number >= 0 && cent->currentState.number < MAX_CLIENTS )
			{
				ci = &cgs.clientinfo[cent->currentState.number];
			}

			if (!ci)
			{
				trap_G2API_CopySpecificGhoul2Model(CG_G2WeaponInstance(cent, weaponNum/*-1*/), 0, toGhoul2, 1); 
			}
			else
			{ //Try both the left hand saber and the right hand saber
				int i = 0;

				while (i < MAX_SABERS)
				{
					if (ci->saber[i].model[0] &&
						ci->ghoul2Weapons[i])
					{
						trap_G2API_CopySpecificGhoul2Model(ci->ghoul2Weapons[i], 0, toGhoul2, i+1); 
					}
					else if (ci->ghoul2Weapons[i])
					{ //if the second saber has been removed, then be sure to remove it and free the instance.
						qboolean g2HasSecondSaber = trap_G2API_HasGhoul2ModelOnIndex(&(toGhoul2), 2);

						if (g2HasSecondSaber)
						{ //remove it now since we're switching away from sabers
							trap_G2API_RemoveGhoul2Model(&(toGhoul2), 2);
						}
						trap_G2API_CleanGhoul2Models(&ci->ghoul2Weapons[i]);
					}

					i++;
				}
			}
		}
		else
		{
			qboolean g2HasSecondSaber = trap_G2API_HasGhoul2ModelOnIndex(&(toGhoul2), 2);

			if (g2HasSecondSaber)
			{ //remove it now since we're switching away from sabers
				trap_G2API_RemoveGhoul2Model(&(toGhoul2), 2);
			}

			if (weaponNum == WP_EMPLACED_GUN)
			{ //a bit of a hack to remove gun model when using an emplaced weap
				if (trap_G2API_HasGhoul2ModelOnIndex(&(toGhoul2), 1))
				{
					trap_G2API_RemoveGhoul2Model(&(toGhoul2), 1);
				}
			}
			else if (weaponNum == WP_MELEE)
			{ //don't want a weapon on the model for this one
				if (trap_G2API_HasGhoul2ModelOnIndex(&(toGhoul2), 1))
				{
					trap_G2API_RemoveGhoul2Model(&(toGhoul2), 1);
				}
			}
			else
			{

				trap_G2API_CopySpecificGhoul2Model(CG_G2WeaponInstance(cent, weaponNum/*-1*/), 0, toGhoul2, 1); 
				//[DualPistols]
				if ( dualWeapon &&
					(weaponNum == WP_BRYAR_PISTOL) )
				{
					trap_G2API_CopySpecificGhoul2Model(CG_G2WeaponInstance2(cent, weaponNum/*-1*/), 0, toGhoul2, 2);
				}
				else if ( dualWeapon &&
					(weaponNum == WP_BRYAR_OLD) )
				{
					trap_G2API_CopySpecificGhoul2Model(CG_G2WeaponInstance2(cent, weaponNum/*-1*/), 0, toGhoul2, 2);
				}
				else if ( dualWeapon &&
					(weaponNum == WP_STUN_BATON) )
				{
					trap_G2API_CopySpecificGhoul2Model(CG_G2WeaponInstance2(cent, weaponNum/*-1*/), 0, toGhoul2, 2);
				}
				//[/DualPistols]					

			}
		}
	}

	//[CoOp]
	// WP_NONE has no weapon instance. Remove both held models so a scripted
	// weapon removal cannot leave the second saber/pistol attached to the actor.
	else
	{
		if (trap_G2API_HasGhoul2ModelOnIndex(&(toGhoul2), 1))
		{
			trap_G2API_RemoveGhoul2Model(&(toGhoul2), 1);
		}
		if (trap_G2API_HasGhoul2ModelOnIndex(&(toGhoul2), 2))
		{
			trap_G2API_RemoveGhoul2Model(&(toGhoul2), 2);
		}
	}
	//[/CoOp]
	
}

void CG_CopyG2WeaponInstance(centity_t *cent, int weaponNum, void *toGhoul2)
{
	CG_CopyG2WeaponInstanceForDualState(cent, weaponNum, toGhoul2,
		CG_ShouldDisplayDualWeapon(cent, NULL, weaponNum));
}

void CG_CheckPlayerG2Weapons(playerState_t *ps, centity_t *cent)
{
	qboolean dualWeapon;
	void *desiredWeapon;
	void *desiredWeapon2;

	if (!ps || !cent || ps->clientNum < 0 || ps->clientNum >= MAX_CLIENTS ||
		ps->weapon < WP_NONE || ps->weapon >= MAX_WEAPONS)
	{
		assert(0);
		return;
	}

	if (ps->pm_flags & PMF_FOLLOW)
	{
		return;
	}

	if (cent->currentState.eType == ET_NPC)
	{
		assert(0);
		return;
	}

	if (ps->eFlags & EF_DEAD)
	{
		cent->ghoul2weapon = NULL;
		cent->ghoul2weapon2 = NULL;
		return;
	}

	if (cent->torsoBolt)
	{
		cent->ghoul2weapon = NULL;
		cent->ghoul2weapon2 = NULL;
		return;
	}

	if (cgs.clientinfo[ps->clientNum].team == TEAM_SPECTATOR ||
		ps->persistant[PERS_TEAM] == TEAM_SPECTATOR)
	{
		cent->ghoul2weapon = NULL;
		cent->ghoul2weapon2 = NULL;
		cg_entities[ps->clientNum].ghoul2weapon = NULL;
		cg_entities[ps->clientNum].ghoul2weapon2 = NULL;
		cent->weapon = cg_entities[ps->clientNum].weapon = WP_NONE;
		return;
	}

	if (!cent->ghoul2 || ps->clientNum != cent->currentState.number)
	{
		return;
	}

	dualWeapon = CG_ShouldDisplayDualWeapon(cent, ps, ps->weapon);
	desiredWeapon = CG_G2WeaponInstance(cent, ps->weapon);
	desiredWeapon2 = dualWeapon ? CG_G2WeaponInstance2(cent, ps->weapon) : NULL;

	if (cent->ghoul2weapon == desiredWeapon && cent->ghoul2weapon2 == desiredWeapon2)
	{
		return;
	}

	CG_CopyG2WeaponInstanceForDualState(cent, ps->weapon, cent->ghoul2, dualWeapon);
	cent->ghoul2weapon = desiredWeapon;
	cent->ghoul2weapon2 = desiredWeapon2;

	if (cent->weapon == WP_SABER && cent->weapon != ps->weapon && !ps->saberHolstered)
	{
		if (cgs.clientinfo[ps->clientNum].saber[0].soundOff)
		{
			trap_S_StartSound(cent->lerpOrigin, cent->currentState.number, CHAN_AUTO,
				cgs.clientinfo[ps->clientNum].saber[0].soundOff);
		}

		if (cgs.clientinfo[ps->clientNum].saber[1].soundOff &&
			cgs.clientinfo[ps->clientNum].saber[1].model[0])
		{
			trap_S_StartSound(cent->lerpOrigin, cent->currentState.number, CHAN_AUTO,
				cgs.clientinfo[ps->clientNum].saber[1].soundOff);
		}
	}
	else if (ps->weapon == WP_SABER && cent->weapon != ps->weapon && !cent->saberWasInFlight)
	{
		if (cgs.clientinfo[ps->clientNum].saber[0].soundOn)
		{
			trap_S_StartSound(cent->lerpOrigin, cent->currentState.number, CHAN_AUTO,
				cgs.clientinfo[ps->clientNum].saber[0].soundOn);
		}

		if (cgs.clientinfo[ps->clientNum].saber[1].soundOn)
		{
			trap_S_StartSound(cent->lerpOrigin, cent->currentState.number, CHAN_AUTO,
				cgs.clientinfo[ps->clientNum].saber[1].soundOn);
		}

		BG_SI_SetDesiredLength(&cgs.clientinfo[ps->clientNum].saber[0], 0, -1);
		BG_SI_SetDesiredLength(&cgs.clientinfo[ps->clientNum].saber[1], 0, -1);
	}

	cent->weapon = ps->weapon;
}


/*
Ghoul2 Insert End
*/

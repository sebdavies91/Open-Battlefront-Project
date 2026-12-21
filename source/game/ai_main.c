// Copyright (C) 1999-2000 Id Software, Inc.
//

/*****************************************************************************
 * name:		ai_main.c
 *
 * desc:		Quake3 bot AI
 *****************************************************************************/


#include <float.h>
#include "g_local.h"
#include "q_shared.h"
#include "botlib.h"		//bot lib interface
#include "be_aas.h"
#include "bg_public.h"
//[SaberSys]
//I think this isn't defined correctly.
#include "../game/be_ea.h"
//#include "be_ea.h"
//[/SaberSys]
#include "be_ai_char.h"
#include "be_ai_chat.h"
#include "be_ai_gen.h"
#include "be_ai_goal.h"
#include "be_ai_move.h"
#include "be_ai_weap.h"
//
#include "ai_main.h"
#include "w_saber.h"
//
#include "chars.h"
#include "inv.h"
#include "syn.h"

extern void G_ApplyCrowdGroundMoveLimit(gentity_t *self, usercmd_t *cmd);
extern qboolean G_CrowdGroundCommand(gentity_t *self, vec3_t direction, float *maxSpeed, qboolean *duck);
extern qboolean G_AIVerticalLift(const gentity_t *mover);
extern qboolean G_AILiftBoardingPoint(gentity_t *self, gentity_t *mover, vec3_t target);
extern qboolean G_AILiftPathClear(gentity_t *self, const vec3_t target);
extern qboolean G_AILiftPathClearAt(gentity_t *self, const vec3_t origin, const vec3_t target);
extern void G_AIRegisterLiftWaypoint(int clientNum, const vec3_t waypoint, const vec3_t goal);
extern qboolean G_AILiftOwnsClient(int clientNum);

/*
#define BOT_CTF_DEBUG	1
*/


//[BotTweaks]
//Make the bot ai run at a seperate fps than the world updates.  This is allow players to
//up the sv_fps without unintentionally upping this as well.
//[TABBot]
//moved to ai_main.h so we could seperate out the tab code into ai_tab.c
//#define BOT_THINK_TIME	1000/bot_fps.integer
//#define BOT_THINK_TIME	0
//[/BotTweaks]

//bot states
bot_state_t	*botstates[MAX_CLIENTS];

unsigned int obp_aiBotThinkCalls = 0;
unsigned int obp_aiBotThinkPeakPerFrame = 0;
unsigned int obp_aiBotThinkLoopFrames = 0;
unsigned int obp_aiBotThinkLoopMsec = 0;
unsigned int obp_aiBotThinkLoopPeakMsec = 0;
unsigned int obp_aiBotInputLoopFrames = 0;
unsigned int obp_aiBotInputLoopMsec = 0;
unsigned int obp_aiBotInputLoopPeakMsec = 0;
unsigned int obp_aiNearestWaypointQueries = 0;
unsigned int obp_aiNearestWaypointCandidates = 0;
unsigned int obp_aiNearestWaypointTraces = 0;
unsigned int obp_aiTrailDistanceQueries = 0;
unsigned int obp_aiTrailDistanceCacheHits = 0;
unsigned int obp_aiTrailDistanceCacheRebuilds = 0;
unsigned int obp_aiTrailDistanceStepsAvoided = 0;

static double obp_trailDistancePrefix[MAX_WPARRAY_SIZE + 1];
static unsigned int obp_trailInvalidPrefix[MAX_WPARRAY_SIZE + 1];
static unsigned int obp_trailOneWayBackPrefix[MAX_WPARRAY_SIZE + 1];
static unsigned int obp_trailOneWayForwardPrefix[MAX_WPARRAY_SIZE + 1];
static int obp_trailCacheWaypointCount = -1;
static int obp_trailCacheEditorFrame = -1;
static qboolean obp_trailCacheValid = qfalse;

void BotAI_ResetOptimizationStats(void)
{
	obp_aiBotThinkLoopFrames = 0;
	obp_aiBotThinkLoopMsec = 0;
	obp_aiBotThinkLoopPeakMsec = 0;
	obp_aiBotInputLoopFrames = 0;
	obp_aiBotInputLoopMsec = 0;
	obp_aiBotInputLoopPeakMsec = 0;
	obp_aiNearestWaypointQueries = 0;
	obp_aiNearestWaypointCandidates = 0;
	obp_aiNearestWaypointTraces = 0;
	obp_aiTrailDistanceQueries = 0;
	obp_aiTrailDistanceCacheHits = 0;
	obp_aiTrailDistanceCacheRebuilds = 0;
	obp_aiTrailDistanceStepsAvoided = 0;
	obp_trailCacheValid = qfalse;
	obp_trailCacheWaypointCount = -1;
	obp_trailCacheEditorFrame = -1;
}

qboolean BotAI_IsValidClientIndex(int clientNum)
{
	return (clientNum >= 0 && clientNum < MAX_CLIENTS) ? qtrue : qfalse;
}

bot_state_t *BotAI_GetState(int clientNum)
{
	if (!BotAI_IsValidClientIndex(clientNum))
	{
		return NULL;
	}

	return botstates[clientNum];
}

//number of bots
int numbots;
//floating point time
float floattime;
//time to do a regular update
float regularupdate_time;
//
static vec3_t botLastPos[MAX_CLIENTS];
static int    botLastSampleTime[MAX_CLIENTS];
static int    botStuckTime[MAX_CLIENTS];
// A timed-out lift is a temporary route constraint, private to this bot. The
// existing botRoute array holds only an accepted authored detour, so neither
// playerState nor native-save/public bot-state layouts need to change.
#define BOT_LIFT_MASK_WORDS ((MAX_WPARRAY_SIZE + 31) / 32)
typedef struct {
    int avoidIndex, avoidUntil, routeCount, routeCursor, routeGoal, retryAt;
    int waitDeadline, waitMoverPlusOne, waitWaypointPlusOne, waitDirection;
    int clearanceUntil;
    float clearanceDistance;
    qboolean trafficDetour; // accepted ordinary-route alternative; lift waits retain their own ownership
    qboolean localContinuation; // no strategic destination was assigned when this route was accepted
    int localDirection; // resume the original roaming direction after reaching its local target
    vec3_t waitOrigin;
    unsigned int avoidMask[BOT_LIFT_MASK_WORDS];
} botLiftDetour_t;
static botLiftDetour_t botLiftDetours[MAX_CLIENTS];
// Only a command checked against the live lift may use its short, fully
// supported boarding seam. This is private input state, never a saved route.
static int botLiftCommandTime[MAX_CLIENTS];
static int botLiftCommandMover[MAX_CLIENTS];
static vec3_t botLiftCommandOrigin[MAX_CLIENTS];
static vec3_t botLiftCommandDirection[MAX_CLIENTS];
typedef struct {
	int until, mover, waypoint, spawnCount, mapStart;
	vec3_t corner, exit;
} botLiftExitLane_t;
static botLiftExitLane_t botLiftExitLanes[MAX_CLIENTS];
static qboolean BotApplyLiftMovement(bot_state_t *bs, bot_input_t *bi);
static qboolean BotLiftCommandPath(const bot_state_t *bs, const vec3_t direction, float distance);
static int botLiftMovers[MAX_GENTITIES], botLiftMoverCount;
static int botLiftMoverScanTime = -1, botLiftMoverMapStart = -1;
static unsigned int botLiftSearchMask[BOT_LIFT_MASK_WORDS];
typedef struct {
    int moverPlusOne, time, mapStart, waypointCount;
    unsigned int mask[BOT_LIFT_MASK_WORDS];
} botLiftMaskCache_t;
static botLiftMaskCache_t botLiftMaskCache[8];
static unsigned int botLiftMaskCacheCursor;
// Failed optional waypoint handoffs are not retraced every AI tick while a
// crowd is stationary. Positive handoffs are never delayed or cached.
typedef struct {
    const wpobject_t *waypoint;
    vec3_t origin;
    int nextIndex, sampleTime, retryAt;
} botWaypointPassProbe_t;
static botWaypointPassProbe_t botWaypointPassProbes[MAX_CLIENTS];
// A final ground brake must not reacquire the same visible node across a
// shaft forever. Only that observed failure enables this local entry repair;
// ordinary waypoint acquisition and authored ability/mover travel stay intact.
typedef struct {
    int until, retryAt, candidate, afterIndex;
    int progressAt, progressWaypoint, pauseUntil;
    int directVetoAt, directVetoSince;
    float afterDistance;
    vec3_t origin, progressOrigin, directVetoOrigin;
} botGroundEntryProbe_t;
static botGroundEntryProbe_t botGroundEntryProbes[MAX_CLIENTS];
// Local collision waits must not erase the longer route-progress deadline.
// This state is private to the bot instance and never enters a save/network layout.
#define BOT_ROUTE_STALL_MS 5000
#define BOT_ROUTE_AVOID_MS 20000
#define BOT_ROUTE_BLOCKED_EDGES 8
#define BOT_ROUTE_MAX_EXTRA_DISTANCE 2048.0f
typedef struct {
    int lastTime, lastAttempt, stalledMS, goalPlusOne, observedPlusOne, lastReachedPlusOne;
    int retryAt, afterIndex, localDirection, localVisitUntil, localPauseUntil;
    int blockedFrom[BOT_ROUTE_BLOCKED_EDGES], blockedTo[BOT_ROUTE_BLOCKED_EDGES];
    int blockedUntil[BOT_ROUTE_BLOCKED_EDGES];
    float bestDistance, afterDistance;
    vec3_t reachedOrigin, scanOrigin;
    qboolean searching, localGoal;
} botRouteProgress_t;
static botRouteProgress_t botRouteProgress[MAX_CLIENTS];
static int botTrafficSearchRoute[MAX_WPARRAY_SIZE];
static void BotObserveRouteProgress(bot_state_t *bs, const bot_input_t *bi, qboolean held);
static qboolean BotDetourFromStalledRoute(bot_state_t *bs);
static qboolean BotLiftRouteActive(const bot_state_t *bs);
static qboolean BotLiftWaypointBlocked(int client, int index);
static qboolean BotAdvanceLiftDetour(bot_state_t *bs, const wpobject_t *touched);
static int    botCTFRoleUpdateTime[TEAM_NUM_TEAMS];
// OBP R70: role assignment still has a calm cadence, but flag-state changes
// invalidate it immediately so teams react to steals/drops/captures at once.
static int    botR70CTFRoleSignature[TEAM_NUM_TEAMS];
static int    botTeamRoleUpdateTime[TEAM_NUM_TEAMS];
static int    botLastEnemyTarget[MAX_CLIENTS];
static int    botLastEnemyTargetTime[MAX_CLIENTS];
static int    botNextEnemyScanTime[MAX_CLIENTS];

// Map-local objective discovery is shared by all bots. Per-bot route ownership
// lets a pickup/owner change invalidate only the old objective's destination.
static int botObjectiveEntityPlusOne[MAX_CLIENTS];
static wpobject_t *botObjectiveWaypoint[MAX_CLIENTS];
static int botHolocronEntities[MAX_GENTITIES];
static int botHolocronCount;
static int botHolocronCacheTime = -1;
static void BotResetObjectiveCaches(void);

static int    botMoveCommitUntil[MAX_CLIENTS];
static int    botMoveCommitFlags[MAX_CLIENTS];

extern vmCvar_t bot_fps;

int BotAI_GetEffectiveThinkMsec(void)
{
	int fps = bot_fps.integer;

	/* Keep the archived cvar useful without allowing a zero divisor or a
	 * sub-millisecond think interval.  The normal/default value remains 20. */
	if (fps < 1)
	{
		fps = 1;
	}
	else if (fps > 125)
	{
		fps = 125;
	}

	return 1000 / fps;
}

int BotAI_GetActiveBotCount(void)
{
	int i;
	int count = 0;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (botstates[i] && botstates[i]->inuse)
		{
			count++;
		}
	}

	return count;
}


extern qboolean G_ValidSaberStyle(gentity_t *ent, int saberStyle);

static int Bot_ValidateSingleSaberStyle(gentity_t *ent, int preferredStyle)
{
	int style;
	int count;

	if (!ent || !ent->client)
	{
		return SS_MEDIUM;
	}

	if (preferredStyle < SS_FAST || preferredStyle > SS_TAVION)
	{
		preferredStyle = SS_MEDIUM;
	}

	if (G_ValidSaberStyle(ent, preferredStyle))
	{
		return preferredStyle;
	}

	style = preferredStyle;
	for (count = SS_FAST; count <= SS_TAVION; count++)
	{
		style++;
		if (style > SS_TAVION)
		{
			style = SS_FAST;
		}

		if (G_ValidSaberStyle(ent, style))
		{
			return style;
		}
	}

	return SS_MEDIUM;
}

static int Bot_SelectSingleSaberCombatStyle(bot_state_t *bs)
{
	gentity_t *self;
	gentity_t *enemy;
	int targetStyle = SS_MEDIUM;
	qboolean enemyUsingSaber = qfalse;
	qboolean enemyInBigMove = qfalse;

	if (!bs)
	{
		return SS_MEDIUM;
	}

	self = &g_entities[bs->client];
	enemy = bs->currentEnemy;

	if (bs->saberStyleBiasTime < level.time)
	{
		bs->saberStyleBias = Q_irand(SS_FAST, SS_TAVION);
		bs->saberStyleBiasTime = level.time + Q_irand(7000, 16000);
	}

	if (enemy && enemy->client)
	{
		enemyUsingSaber = (enemy->client->ps.weapon == WP_SABER);
		enemyInBigMove = (BG_SaberInKata(enemy->client->ps.saberMove)
			|| BG_SaberInSpecial(enemy->client->ps.saberMove)
			|| enemy->client->ps.saberMove == LS_SPINATTACK
			|| enemy->client->ps.saberMove == LS_SPINATTACK_DUAL);
	}

	if (enemy && enemyInBigMove && bs->frame_Enemy_Len < 128)
	{
		// TAVION/purple is MAKASHI: FAST/SORESU + MEDIUM/SHII-CHO hybrid, keep it in the close pressure bucket.
		targetStyle = (bs->saberStyleBias == SS_TAVION) ? SS_TAVION : SS_FAST;
	}
	else if (enemy && enemy->health > 175 && bs->frame_Enemy_Len > 96)
	{
		// DESANN/green is JUYO: MEDIUM/SHII-CHO + STRONG/DJEM SO hybrid, prefer it for stronger ranged/punish choices.
		targetStyle = (bs->saberStyleBias == SS_DESANN) ? SS_DESANN : SS_STRONG;
	}
	else if (enemy && enemy->health < 55)
	{
		targetStyle = (bs->saberStyleBias == SS_TAVION) ? SS_TAVION : SS_FAST;
	}
	else if (bs->frame_Enemy_Len < 70)
	{
		targetStyle = (bs->saberStyleBias == SS_TAVION) ? SS_TAVION : SS_FAST;
	}
	else if (enemyUsingSaber && bs->cur_ps.stats[STAT_DODGE] < 45)
	{
		targetStyle = (bs->saberStyleBias == SS_DESANN || bs->saberStyleBias == SS_TAVION) ? bs->saberStyleBias : SS_MEDIUM;
	}
	else if (bs->frame_Enemy_Len > 140)
	{
		targetStyle = (bs->saberStyleBias == SS_DESANN) ? SS_DESANN : SS_STRONG;
	}
	else
	{
		targetStyle = bs->saberStyleBias;
	}

	return Bot_ValidateSingleSaberStyle(self, targetStyle);
}

static qboolean BotForceIsOffensive(int forcePower)
{
    switch (forcePower)
    {
        case FP_GRIP:
        case FP_LIGHTNING:
        case FP_DRAIN:
        case FP_RAGE:
        case FP_PUSH:
        case FP_PULL:
        case FP_TELEPATHY:
        case FP_SABERTHROW:
            return qtrue;
        default:
            return qfalse;
    }
}

static qboolean CarryingCapObjective(const bot_state_t *bs)
{
	// PW_* are enum values, not preprocessor macros.
	return bs && (bs->cur_ps.powerups[PW_REDFLAG] ||
		bs->cur_ps.powerups[PW_BLUEFLAG] || bs->cur_ps.powerups[PW_NEUTRALFLAG]);
}

static qboolean BotNeedsHealing(const bot_state_t *bs)
{
	return bs && bs->client >= 0 && bs->client < MAX_CLIENTS &&
		g_entities[bs->client].health > 0 &&
		g_entities[bs->client].health < bs->cur_ps.stats[STAT_MAX_HEALTH];
}

static qboolean BotMayAcceptPrivateDuel(const bot_state_t *bs, const gentity_t *challenger)
{
	return bs && challenger && challenger->inuse && challenger->client &&
		challenger->health > 0 && challenger->s.number >= 0 && challenger->s.number < level.maxclients &&
		bot_honorableduelacceptance.integer && g_privateDuel.integer &&
		g_gametype.integer != GT_DUEL && g_gametype.integer != GT_POWERDUEL &&
		bs->botOrder == BOTORDER_NONE && !CarryingCapObjective(bs) &&
		!bs->cur_ps.duelInProgress && !challenger->client->ps.duelInProgress &&
		challenger->client->ps.duelIndex == bs->client && challenger->client->ps.duelTime > level.time;
}

static qboolean BotForceActionAvailable(bot_state_t *bs, int power)
{
	if (!bs || power < 0 || power >= NUM_FORCE_POWERS ||
		!bot_forcepowers.integer || (g_forcePowerDisable.integer & (1 << power)))
	{
		return qfalse;
	}
	// Includes CTY carrier immunity, private-duel restrictions and other
	// authoritative gameplay restrictions. It does not grant powers or weights.
	return BG_CanUseFPNow(g_gametype.integer, &bs->cur_ps, level.time, power);
}

/*
 * Legacy entry points: TAB/AOTC/HYBRID used to live in separate .c files.
 * We keep the symbols so the rest of the code (and project files) don't need
 * to change. The behavioural differences live inside StandardBotAI via
 * botType checks and small "style patches".
 */
void TAB_StandardBotAI(bot_state_t *bs, float thinktime);
void AOTC_StandardBotAI(bot_state_t *bs, float thinktime);
void HYBRID_StandardBotAI(bot_state_t *bs, float thinktime);
void StandardBotAI(bot_state_t *bs, float thinktime);

int BotGetWeaponRange(bot_state_t *bs);

static int    botCliffJumpUntil[MAX_CLIENTS];
static int    botCliffJumpHoldUntil[MAX_CLIENTS];
static int    botCliffJumpScale[MAX_CLIENTS];
static vec3_t botCliffJumpDirection[MAX_CLIENTS];
static int    botLedgeHangStart[MAX_CLIENTS];
static int    botLedgeLastZ[MAX_CLIENTS];
static int    botLedgeForceDropUntil[MAX_CLIENTS];
static int    botWPCommitUntil[MAX_CLIENTS];
static int    botWPCommitIndex[MAX_CLIENTS];
// Helps prevent "ping-pong" between two adjacent waypoints when switching branches.
static int    botPrevWPCommitIndex[MAX_CLIENTS];
// --- Combat cover/peek state (kept external to bot_state_t to avoid ABI churn) ---
static int    botCoverUntil[MAX_CLIENTS];
static int    botCoverWpIndex[MAX_CLIENTS];
static int    botPeekUntil[MAX_CLIENTS];
static int    botPeekState[MAX_CLIENTS]; // 0=in cover, 1=peek/out

static int    botWPLastProgressTime[MAX_CLIENTS];

// Waypoint ping-pong / loop detection (helps maps where bots oscillate at corners/doors)
static int    botLastWPVisited[MAX_CLIENTS];
static int    botPrevWPVisited[MAX_CLIENTS];
static int    botLastWPSwitchTime[MAX_CLIENTS];
static int    botWPPingPongCount[MAX_CLIENTS];

static float  botWPLastProgressDist[MAX_CLIENTS];
static int    botLastThermalTime[MAX_CLIENTS];

// Force/item "cover" throttles (do not change loadouts; only decide when to use what the bot already has).
static int    botForceCoverUntil[MAX_CLIENTS];
static int    botItemCoverUntil[MAX_CLIENTS];


// Burst-fire gating for trooper-like bots (AOTC/HYBRID).
// Helps them feel less like perfect aimbots and more like Battlefront-style suppression.
static int    botBurstFireUntil[MAX_CLIENTS];
static int    botBurstFireCooldownUntil[MAX_CLIENTS];
/* A cached EA command may outlive its vehicle occupant between AI thinks. */
static qboolean botVehicleFireSuppressed[MAX_CLIENTS];

// Timestamp of last time this bot took damage (separate from bs->lastHurt pointer).
static int    botLastHurtTime[MAX_CLIENTS];

// OBP R66 combat-awareness state. Kept external to bot_state_t to avoid ABI/protocol churn.
// Danger scans are cached and staggered so 64 bots do not walk the entire entity list every frame.
static int    botR66DangerScanNext[MAX_CLIENTS];
static int    botR66DangerEntityPlusOne[MAX_CLIENTS]; // 0 = none; otherwise entityNum + 1

// OBP R68 combat-navigation state. External arrays preserve bot_state_t ABI.
// The +1 encoding keeps entity 0 distinguishable from the uninitialized state.
static int    botR68CombatEnemyPlusOne[MAX_CLIENTS];

// OBP R69 navigation-recovery/congestion state. External arrays preserve bot_state_t ABI.
// Congestion is sampled once and shared by both cluster and personal-space responses.
static int    botR69CongestionScanNext[MAX_CLIENTS];
static int    botR69NearestMatePlusOne[MAX_CLIENTS];
static int    botR69NearbyMateCount[MAX_CLIENTS];
static vec3_t botR69ClusterCenter[MAX_CLIENTS];
static int    botR69StuckWpIndex[MAX_CLIENTS];
static float  botR69StuckWpDist[MAX_CLIENTS];
static int    botR69EscapeSide[MAX_CLIENTS]; // -1 = left, +1 = right
static int    botR69EscapeUntil[MAX_CLIENTS];

// OBP R71 squad cooperation.  The nearest combat mate is sampled inside the
// existing R69 staggered teammate walk; there is no second client-table scan.
static int    botR71CombatMatePlusOne[MAX_CLIENTS];

// OBP R72 local fireteam tactics.  The same R69 walk now remembers the second
// nearest combat-capable teammate as well.  This expands local cooperation to
// a three-bot fireteam without adding another MAX_CLIENTS scan or ABI fields.
static int    botR72SecondCombatMatePlusOne[MAX_CLIENTS];
static int    botR72CombatMateCount[MAX_CLIENTS];


// -----------------------------------------------------------------
// Forward declarations for style/R66 helpers (avoid implicit externs)
// -----------------------------------------------------------------
static gentity_t *BotR66_GetCachedDanger(bot_state_t *bs, qboolean allowScan);

// -----------------------------------------------------------------
// Style variance (does NOT touch loadouts/weights)
// -----------------------------------------------------------------
static qboolean botStylePersonalityInit[MAX_CLIENTS];
static float    botStylePersonalityScalar[MAX_CLIENTS];
static int      botStyleCircleDir[MAX_CLIENTS]; // 0 = left, 1 = right

static float BotStyle_GetPersonalityScalar(bot_state_t *bs)
{
    int clientNum;
    float scalar;
    int jitterPct;

    if (!bs)
    {
        return 1.0f;
    }

    clientNum = bs->client;
    if (clientNum < 0 || clientNum >= MAX_CLIENTS)
    {
        return 1.0f;
    }

    if (botStylePersonalityInit[clientNum])
    {
        return botStylePersonalityScalar[clientNum];
    }

    // Default bots remain deterministic, but alternate their preferred combat lane
    // by client number so a whole team does not sidestep in the same direction.
    if ((bs && bs->settings.botType == BOT_DEFAULT))
    {
        botStylePersonalityInit[clientNum] = qtrue;
        botStylePersonalityScalar[clientNum] = 1.0f;
        botStyleCircleDir[clientNum] = (clientNum & 1);
        return 1.0f;
    }

    // TAB: intentionally tighter variance ("samey" within TAB is OK).
    // HYBRID/AOTC: more variance so they don't feel copy-pasted.
    jitterPct = 0;
    if ((bs && bs->settings.botType == BOT_TAB))
    {
        jitterPct = Q_irand(-5, 5);
    }
    else if ((bs && bs->settings.botType == BOT_HYBRID))
    {
        jitterPct = Q_irand(-12, 12);
    }
    else if ((bs && bs->settings.botType == BOT_AOTC))
    {
        jitterPct = Q_irand(-18, 18);
    }

    scalar = 1.0f + ((float)jitterPct * 0.01f);

    // Safety clamp
    if (scalar < 0.80f)
        scalar = 0.80f;
    if (scalar > 1.25f)
        scalar = 1.25f;

    botStylePersonalityInit[clientNum] = qtrue;
    botStylePersonalityScalar[clientNum] = scalar;
    botStyleCircleDir[clientNum] = Q_irand(0, 1);
    return scalar;
}

/*
 * OBP R92: the custom bot combat styles used to walk all 64 client slots twice
 * in immediate succession: once for nearby friendlies and once for enemies.
 * Count both sides from the same live snapshot instead.  This keeps the exact
 * 700-unit/team/death/spectator rules while halving this per-bot O(MAX_CLIENTS)
 * work in the TAB/AOTC/HYBRID combat path.
 */
static void BotStyle_CountNearbyClientsBySide(const bot_state_t *bs, float radius, int *friendsNear, int *enemiesNear)
{
    int i;
    float r2;
    team_t myTeam;
    vec3_t d;
    const gentity_t *me;

    if (friendsNear)
        *friendsNear = 0;
    if (enemiesNear)
        *enemiesNear = 0;

    if (!bs || !friendsNear || !enemiesNear)
        return;

    me = &g_entities[bs->client];
    myTeam = me->client ? me->client->sess.sessionTeam : TEAM_FREE;
    r2 = radius * radius;

    for (i = 0; i < level.maxclients; i++)
    {
        const gentity_t *ent = &g_entities[i];

        if (i == bs->client)
            continue;
        if (!ent->inuse || !ent->client)
            continue;
        if (ent->health <= 0)
            continue;
        if (ent->client->sess.sessionTeam == TEAM_SPECTATOR)
            continue;

        VectorSubtract(ent->client->ps.origin, bs->origin, d);
        if (VectorLengthSquared(d) > r2)
            continue;

        if (myTeam == TEAM_FREE)
        {
            /* Preserve the old FFA rule: everyone else is an enemy and there
             * are no friendlies. */
            (*enemiesNear)++;
        }
        else if (ent->client->sess.sessionTeam == myTeam)
        {
            (*friendsNear)++;
        }
        else
        {
            (*enemiesNear)++;
        }
    }
}


// Find a nearby waypoint that acts like 'cover' by breaking LOS to the enemy.
// We use existing snipe/camp waypoints as proxy cover points (common in MP waypoint packs).
static int BotFindNearbyCoverWaypoint(bot_state_t *bs, const vec3_t enemyOrg)
{
    int i;
    int best = -1;
    float bestScore = -999999.0f;
    trace_t tr;
    vec3_t start, end, toWp;

    if (!bs || gWPNum <= 0)
        return -1;

    for (i = 0; i < gWPNum; i++)
    {
        wpobject_t *wp = gWPArray[i];
        float dMe, dEnemy, score;

        if (!wp)
            continue;
        if (!wp->inuse)
            continue;

        // Prefer existing camp/snipe points as "cover" proxies.
        if (!(wp->flags & WPFLAG_SNIPEORCAMP) && !(wp->flags & WPFLAG_SNIPEORCAMPSTAND))
            continue;

        VectorSubtract(wp->origin, bs->origin, toWp);
        dMe = VectorLength(toWp);
        if (dMe > 900.0f)
            continue;

        // Avoid running to a cover point that is basically on top of the enemy.
        VectorSubtract(enemyOrg, wp->origin, toWp);
        dEnemy = VectorLength(toWp);
        if (dEnemy < 220.0f)
            continue;

        // Cover check: LOS from waypoint to enemy must be blocked.
        VectorCopy(wp->origin, start);
        VectorCopy(enemyOrg, end);
        trap_Trace(&tr, start, NULL, NULL, end, bs->client, MASK_SOLID);
        if (tr.fraction > 0.85f)
            continue;

        // Score: closer to us is better, moderate distance to enemy is better.
        score = 0.0f;
        score += (900.0f - dMe);
        score += (dEnemy > 400.0f ? 50.0f : 0.0f);

        if (score > bestScore)
        {
            bestScore = score;
            best = i;
        }
    }

    return best;
}

static void BotStyle_ChooseCover(bot_state_t *bs, float personality)
{
	int n = bs->client;
	if (!bs->currentEnemy || bs->wpCamping || bs->beStill > level.time ||
		(bs->wpCurrent && bs->frame_Waypoint_Vis) || bs->botOrder != BOTORDER_NONE ||
		(bs->settings.botType != BOT_AOTC && bs->settings.botType != BOT_HYBRID) ||
		BotGetWeaponRange(bs) == BWEAPONRANGE_MELEE || bs->cur_ps.weapon == WP_SABER) {
		botCoverUntil[n] = 0;
		return;
	}
	if (bs->coverTarget != bs->currentEnemy->s.number)
		botCoverUntil[n] = 0;
	if (botCoverUntil[n] > level.time) {
		int index = botCoverWpIndex[n];
		if (index < 0 || index >= gWPNum || !gWPArray[index] || !gWPArray[index]->inuse) {
			botCoverUntil[n] = 0;
			return;
		}
		VectorCopy(gWPArray[index]->origin, bs->goalPosition);
		if (DistanceSquared(bs->origin, bs->goalPosition) > 40*40)
			return;
		if (botPeekUntil[n] <= level.time) {
			botPeekState[n] = !botPeekState[n];
			botPeekUntil[n] = level.time + (botPeekState[n] ? 280 : 450) + (int)(140 * personality);
		}
		if (botPeekState[n]) {
			vec3_t side, toward;
			VectorSubtract(bs->lastEnemySpotted, bs->origin, toward);
			VectorSet(side, toward[1], -toward[0], 0);
			if (VectorNormalize(side)) {
				if (!botStyleCircleDir[n]) VectorScale(side, -1, side);
				if (G_FindCrowdStep(&g_entities[n], side, 32, STEPSIZE * 2))
					VectorMA(bs->origin, 32, side, bs->goalPosition);
			}
		}
		return;
	}
	if (!bs->frame_Enemy_Vis || bs->coverSearchTime > level.time || !gWPNum ||
		bs->frame_Enemy_Len <= 360 || bs->frame_Enemy_Len >= 1400)
		return;
	bs->coverSearchTime = level.time + 850 + (n % 13) * 43;
	int friends, enemies;
	BotStyle_CountNearbyClientsBySide(bs, 700, &friends, &enemies);
	int pressure = (enemies > friends) + (g_entities[n].health < 40) + (botLastHurtTime[n] > level.time - 1200);
	if (pressure < 2)
		return;
	int index = BotFindNearbyCoverWaypoint(bs, bs->currentEnemy->r.currentOrigin);
	if (index >= 0) {
		bs->coverTarget = bs->currentEnemy->s.number;
		botCoverWpIndex[n] = index;
		botCoverUntil[n] = level.time + 2200 + (int)(600 * personality);
		botPeekUntil[n] = level.time + 350;
		botPeekState[n] = 0;
		VectorCopy(gWPArray[index]->origin, bs->goalPosition);
	}
}

// Translate the selected loadout and the current fight into ground movement.
// Shooting, ability selection and inventory remain in their existing handlers.
static void BotStyle_CombatFootwork(bot_state_t *bs, bot_input_t *bi)
{
	gentity_t *self = &g_entities[bs->client], *enemy = bs->currentEnemy;
	int type = bs->settings.botType;
	if (type == BOT_DEFAULT || !enemy || !enemy->inuse || enemy->health <= 0 || !bs->frame_Enemy_Vis ||
		!self->client || self->health <= 0 || bs->cur_ps.pm_type != PM_NORMAL ||
		bs->cur_ps.groundEntityNum != ENTITYNUM_WORLD || bs->cur_ps.m_iVehicleNum || bs->wpCamping ||
		bs->beStill > level.time || botCoverUntil[bs->client] > level.time ||
		bs->botOrder != BOTORDER_NONE || bs->state_Forced || bs->ctfState == CTFSTATE_GETFLAGHOME ||
		bs->siegeState != SIEGESTATE_NONE || bs->teamplayState == TEAMPLAYSTATE_FOLLOWING ||
		bs->cur_ps.powerups[PW_REDFLAG] || bs->cur_ps.powerups[PW_BLUEFLAG] ||
		bs->forceMove_Up || bs->forceMove_Forward || bs->forceMove_Right ||
		self->client->passUsedUntil > level.time || (bs->wpCurrent && bs->wpCurrent->flags) ||
		bs->cur_ps.saberLockTime > level.time || bs->cur_ps.forceHandExtend == HANDEXTEND_KNOCKDOWN ||
		(bs->cur_ps.pm_flags & PMF_STUCK_TO_WALL) || bs->forceJumping > level.time) {
		bs->combatStepUntil = 0;
		return;
	}

	int range = BotGetWeaponRange(bs);
	qboolean melee = (range == BWEAPONRANGE_MELEE || range == BWEAPONRANGE_SABER);
	qboolean channel = (bs->cur_ps.fd.forcePowersActive & ((1 << FP_GRIP) | (1 << FP_LIGHTNING) | (1 << FP_DRAIN))) != 0;
	int stance = channel ? 2 : melee ? 1 : 0;
	if (bs->combatStepUntil <= level.time || bs->combatStepTarget != enemy->s.number || bs->combatStepStance != stance) {
		bs->combatStepUntil = level.time + 220 + (bs->client % 11) * 17;
		bs->combatStepTarget = enemy->s.number;
		bs->combatStepStance = stance;
		bs->combatStepSpeed = -1;
		vec3_t forward, right, direction;
		VectorSubtract(enemy->r.currentOrigin, bs->origin, forward);
		if (fabsf(forward[2]) > 120)
			return;
		forward[2] = 0;
		float distance = VectorNormalize(forward);
		if (distance < 1 || distance > 1100)
			return;
		VectorSet(right, forward[1], -forward[0], 0);
		// Offset the attack cycles so a whole firing line does not move at once.
		int beat = (level.time + bs->client * 137) % 1600;
		float approach = 0, lateral = 0;
		int speed = 300;
		if (channel && type != BOT_AOTC) {
			// Keep a facing lane while the chosen sustained power is active.
			approach = distance > 225 ? 1 : distance < 84 ? -0.7f : 0;
			lateral = 0.55f;
			speed = 215;
		} else if (melee || type == BOT_TAB) {
			// Close on an angle, then circle in contact range. A ranged TAB
			// loadout presses closer without running into the target.
			float reach = melee ? 80 : 180;
			approach = distance > reach ? 1 : distance < reach * 0.5f ? -0.45f : 0.22f;
			lateral = distance > reach ? 0.25f : 0.95f;
			speed = distance > reach ? 400 : 275;
		} else if (type == BOT_AOTC) {
			// Rifle line: advance in bounds, plant for a burst, step off the
			// line under pressure. Inside the minimum range, withdraw at speed.
			float standOff = range == BWEAPONRANGE_LONG ? 580 : 410;
			approach = distance < standOff * 0.72f ? -1 : distance > standOff * 1.45f ? 1 : 0;
			qboolean reposition = beat > 1060 || bs->combatLaneBlockedUntil > level.time ||
				botLastHurtTime[bs->client] > level.time - 550;
			lateral = approach != 0 ? 0.28f : (float)reposition;
			speed = approach != 0 ? 350 : 220;
		} else if (type == BOT_HYBRID) {
			// A gun-equipped hybrid flanks at intermediate range. A vulnerable
			// opponent offers a brief opportunity to advance with that same gun.
			qboolean opening = enemy->client && enemy->client->ps.forceHandExtend == HANDEXTEND_KNOCKDOWN;
			approach = opening || distance > 440 ? 1 : distance < 160 ? -0.65f : 0.10f;
			lateral = opening ? 0.20f : 0.9f;
			speed = opening ? 380 : 285;
		} else {
			return;
		}
		if (approach == 0 && lateral == 0) {
			bs->combatStepSpeed = 0;
			VectorClear(bs->combatStepDir);
		} else {
			int sign = botStyleCircleDir[bs->client] ? 1 : -1;
			for (int i = 0; i < 2; ++i, sign = -sign) {
				VectorScale(forward, approach, direction);
				VectorMA(direction, lateral * sign, right, direction);
				VectorNormalize(direction);
				if (G_FindCrowdStep(self, direction, 40, STEPSIZE * 2)) {
					VectorCopy(direction, bs->combatStepDir);
					bs->combatStepSpeed = speed;
					botStyleCircleDir[bs->client] = sign > 0;
					break;
				}
			}
		}
	}
	if (bs->combatStepSpeed < 0)
		return;
	bi->actionflags &= ~(ACTION_MOVEFORWARD | ACTION_MOVEBACK | ACTION_MOVELEFT | ACTION_MOVERIGHT);
	if (!bs->doWalk && bs->combatStepSpeed >= 275)
		bi->actionflags &= ~ACTION_WALK;
	VectorCopy(bs->combatStepDir, bi->dir);
	bi->speed = bs->combatStepSpeed;
}



//
// ---- Bot movement & mobility tunables ------------------------------------
//

// Cliff / drop checks
#define BOT_DROP_CHECK_DIST   72.0f   // how far ahead we probe for drops
#define BOT_MAX_SAFE_DROP             64.0f   // anything deeper is considered dangerous
#define BOT_DROP_TRACE_DEPTH  1024.0f   // how far down we trace for ground
#define BOT_FATAL_DROP        320.0f   // treat as fatal unless mobility
#define BOT_LEDGE_MAX_HANG_MS        2200   // ms before forcing escape from ledge hang
#define BOT_LEDGE_PROGRESS_EPS_Z        6      // minimal Z progress to count as climbing
#define BOT_LEDGE_FORCE_DROP_MS         600    // ms to hold drop input

// Cluster / spacing
#define BOT_CLUSTER_RADIUS            96.0f   // radius for "cluster" around this bot
#define BOT_CLUSTER_MIN_TEAMMATES      2      // minimum teammates nearby to count as cluster
#define BOT_WP_COMMIT_MS              2800    // ms to commit to a waypoint direction before switching
#define BOT_WP_PROGRESS_CHECK_MS       900    // ms between progress checks
#define BOT_WP_PROGRESS_EPS           64.0f   // distance improvement threshold to count as progress
#define BOT_WP_REROUTE_PENALTY_MS     1400    // ignore current dest briefly after reroute
#define BOT_R68_COMBAT_DEST_REFRESH_MS 600    // stable high-level destination while fighting
#define BOT_R68_COMBAT_BRANCH_HOLD_MS  900    // keep a chosen combat lane long enough to clear a corner

// ---------------------------------------------------------------------------
// Navigation profiles per botType (movement/pathing only).
// Keep BOT_DEFAULT identical to stock JKA behaviour unless explicitly stated.
// ---------------------------------------------------------------------------
typedef struct bot_nav_profile_s {
    int   wpCommitMS;
    int   wpProgressCheckMS;
    float wpProgressEps;
    int   routeOptimizeIntervalMS;
    float coverPreference;     // >0 prefers cover-ish WPs (AOTC), <0 avoids them (TAB)
    float jumpAversion;        // >0 avoids WPFLAG_JUMP/forceJumpTo, <0 prefers vertical
    float backtrackPenalty;    // added when selecting the prev committed WP
} bot_nav_profile_t;

static bot_nav_profile_t BotNavProfile(const bot_state_t *bs)
{
    bot_nav_profile_t p;

    // Baseline: tuned to current behaviour (BOT_DEFAULT / stock-ish).
    p.wpCommitMS              = BOT_WP_COMMIT_MS;
    p.wpProgressCheckMS       = BOT_WP_PROGRESS_CHECK_MS;
    p.wpProgressEps           = BOT_WP_PROGRESS_EPS;
    p.routeOptimizeIntervalMS = 1500;
    p.coverPreference         = 0.0f;
    p.jumpAversion            = 0.0f;
    p.backtrackPenalty        = 256.0f;

    if (!bs)
        return p;

    switch (bs->settings.botType)
    {
    default:
    case BOT_DEFAULT:
        // Do not touch baseline.
        break;

    case BOT_TAB:      // Force Unleashed-ish: decisive, aggressive, vertical
        p.wpCommitMS              = 3600;
        p.wpProgressCheckMS       = 700;
        p.wpProgressEps           = 56.0f;
        p.routeOptimizeIntervalMS = 900;
        p.coverPreference         = -0.20f;
        p.jumpAversion            = -0.65f;
        p.backtrackPenalty        = 192.0f;
        break;

    case BOT_AOTC:     // Battlefront-ish: cover seeking, lane-ish, avoids parkour
        p.wpCommitMS              = 2400;
        p.wpProgressCheckMS       = 1100;
        p.wpProgressEps           = 72.0f;
        p.routeOptimizeIntervalMS = 1900;
        p.coverPreference         = 0.55f;
        p.jumpAversion            = 0.80f;
        p.backtrackPenalty        = 340.0f;
        break;

    case BOT_HYBRID:   // Mix: a bit more decisive + some cover bias
        p.wpCommitMS              = 3000;
        p.wpProgressCheckMS       = 900;
        p.wpProgressEps           = 64.0f;
        p.routeOptimizeIntervalMS = 1400;
        p.coverPreference         = 0.20f;
        p.jumpAversion            = 0.20f;
        p.backtrackPenalty        = 280.0f;
        break;
    }

    return p;
}

// Personal space
#define BOT_PERSONAL_RADIUS           64.0f   // if teammates are closer than this, separate
#define BOT_SEPARATION_SLOWSPEED     140.0f   // only separate when slower than this

// OBP R69 shared congestion/recovery tuning.
#define BOT_R69_CONGESTION_SCAN_BASE_MS  160
#define BOT_R69_CONGESTION_SCAN_JITTER    61
#define BOT_R69_ROUTE_PROGRESS_EPS        6.0f
#define BOT_R69_ESCAPE_HOLD_MS           700

// OBP R71 squad/fireteam cooperation.  These tune only decisions made from
// teammate state already collected by the R69 cache.
#define BOT_R71_FIRETEAM_RADIUS          560.0f
#define BOT_R71_SUPPORT_DELTA             72.0f
#define BOT_R71_SUPPORT_MIN_ENEMY_DIST   320.0f
#define BOT_R71_SUPPORT_MAX_ENEMY_DIST   950.0f
#define BOT_R71_FORMATION_BACK            96.0f
#define BOT_R71_FORMATION_SIDE           112.0f

// OBP R72 fireteam pressure/cover tuning.  These operate only on the cached
// R69/R71 teammate snapshot and existing combat state.
#define BOT_R72_SPEARHEAD_HURT_PENALTY    260.0f
#define BOT_R72_SPEARHEAD_TIE_BAND          64.0f
#define BOT_R72_HURT_HANDOFF_MS             900
#define BOT_R72_ADVANCE_MIN_ENEMY_DIST     480.0f
#define BOT_R72_ADVANCE_MAX_ENEMY_DIST    1120.0f
#define BOT_R72_SUPPORT_MIN_ENEMY_DIST     340.0f
#define BOT_R72_SUPPORT_MAX_ENEMY_DIST    1080.0f

// Door / jam handling
#define BOT_DOOR_CLUSTER_RADIUS       96.0f   // how far around a door we look for teammates
#define BOT_DOOR_YIELD_TOLERANCE       8.0f   // distance tolerance when deciding who is "closest"

// Jetpack tunables
#define BOT_JP_VERTICAL_DELTA_ENEMY   64.0f   // enemy/route height diff to want vertical help
#define BOT_JP_GAP_MIN_DROP           64.0f   // drop to consider a "gap" that needs help
#define BOT_JP_HELP_INTERVAL         50      // ms between extra jump pulses for gaps
#define BOT_JP_MIN_HEADROOM           48.0f   // minimum free vertical space to start climbs safely
#define BOT_JP_UP_TRACE              192.0f   // how far up we trace to measure headroom
#define BOT_JP_TRAVEL_MIN_LEN         360.0f   // waypoint distance to prefer jetpack travel
#define BOT_JP_TRAVEL_MIN_DZ          64.0f   // vertical delta to prefer jetpack
#define BOT_JP_RETRY_COOLDOWN         350      // ms between jetpack start attempts

// Grapple tunables
#define BOT_GRAPPLE_MAX_HOLD_MS      5000      // hard cap on how long we keep the button down
#define BOT_GRAPPLE_DECIDE_INTERVAL  200      // how often we re-check (logic tick)
#define BOT_GRAPPLE_USE_COOLDOWN     3800      // ms between actual grapple uses
#define BOT_GRAPPLE_MIN_DIST        512.0f    // min distance to enemy/path to consider grapple
#define BOT_GRAPPLE_MIN_DZ          0.0f    // min vertical difference to enemy
#define BOT_GRAPPLE_MAX_DIST       2000.0f    // beyond this, don't bother
#define BOT_GRAPPLE_TRACE_RANGE    2200.0f    // farther hook search for travel    // how far to look for a hook surface

// When distance^2 to hook <= this, we consider "distance == 0" (reached hook)
#define BOT_GRAPPLE_REACH_EPSILON_SQ   9.0f   // ~3 units

// State-sync tolerances.  These keep the beam tied to real grapple use:
// give the hook a short time to spawn/attach, but release stale/passive tethers.
#define BOT_GRAPPLE_FIRE_GRACE_MS      650      // max time to wait for a hook entity after pressing grapple
#define BOT_GRAPPLE_ATTACH_GRACE_MS    1200     // max time to show a flying/unattached hook before retrying
#define BOT_GRAPPLE_PASSIVE_GRACE_MS   1400     // max time to stay ceiling-hooked while grounded/not lifting
#define BOT_GRAPPLE_MIN_UPVEL          80.0f    // must exceed this to count as being lifted

// Minimum vertical difference for a valid hook point (prefer climbing)
#define BOT_GRAPPLE_MIN_HOOK_DZ       256.0f   // hook must be at least this much above eyes
#define BOT_GRAPPLE_GAP_HOOK_DZ       420.0f   // fatal-gap grapple must hook high enough to pull the bot upward


//for siege:
extern int rebel_attackers;
extern int imperial_attackers;
extern qboolean G_SiegeGetCompletionStatus(int team, int objective);

//[AotCAI]
extern vmCvar_t bot_cpu_usage;
//[/AotCAI]

//[SaberSys]
//RAFIXME - Part of hack to prevent bots from being stupid and doing fakes all the time
extern qboolean PM_SaberInStart( int move );
extern qboolean PM_SaberInTransition( int move );
//[/SaberSys]

boteventtracker_t gBotEventTracker[MAX_CLIENTS];

//rww - new bot cvars..
vmCvar_t bot_forcepowers;
vmCvar_t bot_forgimmick;
vmCvar_t bot_honorableduelacceptance;
vmCvar_t bot_pvstype;
vmCvar_t bot_normgpath;
#ifndef FINAL_BUILD
vmCvar_t bot_getinthecarrr;
#endif

#ifdef _DEBUG
vmCvar_t bot_nogoals;
vmCvar_t bot_debugmessages;
#endif

vmCvar_t bot_attachments;
vmCvar_t bot_camp;

vmCvar_t bot_wp_info;
vmCvar_t bot_wp_edit;
vmCvar_t bot_wp_clearweight;
vmCvar_t bot_wp_distconnect;
vmCvar_t bot_wp_visconnect;

//[BotTweaks]
vmCvar_t bot_fps;

vmCvar_t bot_wp_editornumber;
//[/BotTweaks]
//end rww

wpobject_t *flagRed;
wpobject_t *oFlagRed;
wpobject_t *flagBlue;
wpobject_t *oFlagBlue;

gentity_t *eFlagRed;
gentity_t *droppedRedFlag;
gentity_t *eFlagBlue;
gentity_t *droppedBlueFlag;

char *ctfStateNames[] = {
	"CTFSTATE_NONE",
	"CTFSTATE_ATTACKER",
	"CTFSTATE_DEFENDER",
	"CTFSTATE_RETRIEVAL",
	"CTFSTATE_GUARDCARRIER",
	"CTFSTATE_GETFLAGHOME",
	"CTFSTATE_MAXCTFSTATES"
};

char *ctfStateDescriptions[] = {
	"I'm not occupied",
	"I'm attacking the enemy's base",
	"I'm defending our base",
	"I'm getting our flag back",
	"I'm escorting our flag carrier",
	"I've got the enemy's flag"
};

char *siegeStateDescriptions[] = {
	"I'm not occupied",
	"I'm attemtping to complete the current objective",
	"I'm preventing the enemy from completing their objective"
};

char *teamplayStateDescriptions[] = {
	"I'm not occupied",
	"I'm following my squad commander",
	"I'm assisting my commanding",
	"I'm attempting to regroup and form a new squad"
};

void BotStraightTPOrderCheck(gentity_t *ent, int ordernum, bot_state_t *bs)
{
	switch (ordernum)
	{
	case 0:
		if (bs->squadLeader == ent)
		{
			bs->teamplayState = 0;
			bs->squadLeader = NULL;
		}
		break;
	case TEAMPLAYSTATE_FOLLOWING:
		bs->teamplayState = ordernum;
		bs->isSquadLeader = 0;
		bs->squadLeader = ent;
		bs->wpDestSwitchTime = 0;
		break;
	case TEAMPLAYSTATE_ASSISTING:
		bs->teamplayState = ordernum;
		bs->isSquadLeader = 0;
		bs->squadLeader = ent;
		bs->wpDestSwitchTime = 0;
		break;
	default:
		bs->teamplayState = ordernum;
		break;
	}
}

void BotSelectWeapon(int client, int weapon)
{
	if (weapon <= WP_NONE)
	{
//		assert(0);
		return;
	}
	trap_EA_SelectWeapon(client, weapon);
}

void BotReportStatus(bot_state_t *bs)
{
	if (g_gametype.integer == GT_TEAM || g_gametype.integer == GT_COOPERATIVE)
	{
		trap_EA_SayTeam(bs->client, teamplayStateDescriptions[bs->teamplayState]);
	}
	else if (g_gametype.integer == GT_SIEGE)
	{
		trap_EA_SayTeam(bs->client, siegeStateDescriptions[bs->siegeState]);
	}
	//[NewGameTypes][EnhancedImpliment]
	//else if (g_gametype.integer == GT_CTF || g_gametype.integer == GT_CTY || g_gametype.integer == GT_ITG)
	else if (g_gametype.integer == GT_CTF || g_gametype.integer == GT_CTY)
	//[NewGameTypes]
	{
		trap_EA_SayTeam(bs->client, ctfStateDescriptions[bs->ctfState]);
	}
}

//accept a team order from a player
void BotOrder(gentity_t *ent, int clientnum, int ordernum)
{
	int stateMin = 0;
	int stateMax = 0;
	int i = 0;
	bot_state_t *targetBot = NULL;

	if (!ent || !ent->client || !ent->client->sess.teamLeader)
	{
		return;
	}

	if (clientnum != -1)
	{
		targetBot = BotAI_GetState(clientnum);
		if (!targetBot)
		{
			return;
		}
	}

	if (clientnum != -1 && !OnSameTeam(ent, &g_entities[clientnum]))
	{
		return;
	}

	//[NewGameTypes][EnhancedImpliment]	
//	if (g_gametype.integer != GT_CTF && g_gametype.integer != GT_CTY && g_gametype.integer != GT_ITG 
//			&& g_gametype.integer != GT_SIEGE && g_gametype.integer != GT_TEAM)

	if (g_gametype.integer != GT_CTF && g_gametype.integer != GT_CTY && g_gametype.integer != GT_SIEGE &&
		g_gametype.integer != GT_TEAM && g_gametype.integer != GT_COOPERATIVE )
	//[/NewGameTypes][/EnhancedImpliment]
	{
		return;
	}

	//[NewGameTypes][EnhancedImpliment]
//	if (g_gametype.integer == GT_CTF || g_gametype.integer == GT_CTY || g_gametype.integer == GT_ITG)
	if (g_gametype.integer == GT_CTF || g_gametype.integer == GT_CTY)
	//[/NewGameTypes][EnhancedImpliment]
	{
		stateMin = CTFSTATE_NONE;
		stateMax = CTFSTATE_MAXCTFSTATES;
	}
	else if (g_gametype.integer == GT_SIEGE)
	{
		stateMin = SIEGESTATE_NONE;
		stateMax = SIEGESTATE_MAXSIEGESTATES;
	}
	else if (g_gametype.integer == GT_TEAM || g_gametype.integer == GT_COOPERATIVE)
	{
		stateMin = TEAMPLAYSTATE_NONE;
		stateMax = TEAMPLAYSTATE_MAXTPSTATES;
	}

	if ((ordernum < stateMin && ordernum != -1) || ordernum >= stateMax)
	{
		return;
	}

	if (clientnum != -1)
	{
		if (ordernum == -1)
		{
			BotReportStatus(targetBot);
		}
		else
		{
			BotStraightTPOrderCheck(ent, ordernum, targetBot);
			targetBot->state_Forced = ordernum;
			targetBot->chatObject = ent;
			targetBot->chatAltObject = NULL;
			if (BotDoChat(targetBot, "OrderAccepted", 1))
			{
				targetBot->chatTeam = 1;
			}
		}
	}
	else
	{
		while (i < MAX_CLIENTS)
		{
			if (botstates[i] && OnSameTeam(ent, &g_entities[i]))
			{
				if (ordernum == -1)
				{
					BotReportStatus(botstates[i]);
				}
				else
				{
					BotStraightTPOrderCheck(ent, ordernum, botstates[i]);
					botstates[i]->state_Forced = ordernum;
					botstates[i]->chatObject = ent;
					botstates[i]->chatAltObject = NULL;
					if (BotDoChat(botstates[i], "OrderAccepted", 0))
					{
						botstates[i]->chatTeam = 1;
					}
				}
			}

			i++;
		}
	}
}

//See if bot is mindtricked by the client in question
int BotMindTricked(int botClient, int enemyClient)
{
	if (!BotAI_IsValidClientIndex(botClient) || !BotAI_IsValidClientIndex(enemyClient) ||
		!g_entities[enemyClient].client)
		return 0;
	return OBP_ClientMaskContains(g_entities[enemyClient].client->ps.fd.mindTrickTargets, botClient);
}
int PassLovedOneCheck(bot_state_t *bs, gentity_t *ent);

void ExitLevel( void );

void QDECL BotAI_Print(int type, char *fmt, ...) { return; }

qboolean WP_ForcePowerUsable( gentity_t *self, forcePowers_t forcePower );

int IsTeamplay(void)
{
	return BG_IsTeamGametype(g_gametype.integer);
}

/*
==================
BotAI_GetClientState
==================
*/
int BotAI_GetClientState( int clientNum, playerState_t *state ) {
	gentity_t	*ent;

	ent = &g_entities[clientNum];
	if ( !ent->inuse ) {
		return qfalse;
	}
	if ( !ent->client ) {
		return qfalse;
	}

	memcpy( state, &ent->client->ps, sizeof(playerState_t) );
	return qtrue;
}

/*
==================
BotAI_GetEntityState
==================
*/
int BotAI_GetEntityState( int entityNum, entityState_t *state ) {
	gentity_t	*ent;

	ent = &g_entities[entityNum];
	memset( state, 0, sizeof(entityState_t) );
	if (!ent->inuse) return qfalse;
	if (!ent->r.linked) return qfalse;
	if (ent->r.svFlags & SVF_NOCLIENT) return qfalse;
	memcpy( state, &ent->s, sizeof(entityState_t) );
	return qtrue;
}

/*
==================
BotAI_GetSnapshotEntity
==================
*/
int BotAI_GetSnapshotEntity( int clientNum, int sequence, entityState_t *state ) {
	int		entNum;

	entNum = trap_BotGetSnapshotEntity( clientNum, sequence );
	if ( entNum == -1 ) {
		memset(state, 0, sizeof(entityState_t));
		return -1;
	}

	BotAI_GetEntityState( entNum, state );

	return sequence + 1;
}

/*
==============
BotEntityInfo
==============
*/
void BotEntityInfo(int entnum, aas_entityinfo_t *info) {
	trap_AAS_EntityInfo(entnum, info);
}

/*
==============
NumBots
==============
*/
int NumBots(void) {
	return numbots;
}

/*
==============
AngleDifference
==============
*/
float AngleDifference(float ang1, float ang2) {
	float diff;

	diff = ang1 - ang2;
	if (ang1 > ang2) {
		if (diff > 180.0) diff -= 360.0;
	}
	else {
		if (diff < -180.0) diff += 360.0;
	}
	return diff;
}

/*
==============
BotChangeViewAngle
==============
*/
float BotChangeViewAngle(float angle, float ideal_angle, float speed) {
	float move;

	angle = AngleMod(angle);
	ideal_angle = AngleMod(ideal_angle);
	if (angle == ideal_angle) return angle;
	move = ideal_angle - angle;
	if (ideal_angle > angle) {
		if (move > 180.0) move -= 360.0;
	}
	else {
		if (move < -180.0) move += 360.0;
	}
	if (move > 0) {
		if (move > speed) move = speed;
	}
	else {
		if (move < -speed) move = -speed;
	}
	return AngleMod(angle + move);
}

/*
==============
BotChangeViewAngles
==============
*/
void BotChangeViewAngles(bot_state_t *bs, float thinktime) {
	float diff, factor, maxchange, anglespeed, disired_speed;
	int i;

	if (bs->ideal_viewangles[PITCH] > 180) bs->ideal_viewangles[PITCH] -= 360;
	
	if (bs->currentEnemy && bs->frame_Enemy_Vis)
	{
		if (bs->settings.skill <= 1)
		{
			factor = (bs->skills.turnspeed_combat*0.4f)*bs->settings.skill;
		}
		else if (bs->settings.skill <= 2)
		{
			factor = (bs->skills.turnspeed_combat*0.6f)*bs->settings.skill;
		}
		else if (bs->settings.skill <= 3)
		{
			factor = (bs->skills.turnspeed_combat*0.8f)*bs->settings.skill;
		}
		else
		{
			factor = bs->skills.turnspeed_combat*bs->settings.skill;
		}
	}
	else
	{
		factor = bs->skills.turnspeed;
	}

	if (factor > 1)
	{
		factor = 1;
	}
	if (factor < 0.001)
	{
		factor = 0.001f;
	}

	maxchange = bs->skills.maxturn;

	//if (maxchange < 240) maxchange = 240;
	maxchange *= thinktime;
	for (i = 0; i < 2; i++) {
		bs->viewangles[i] = AngleMod(bs->viewangles[i]);
		bs->ideal_viewangles[i] = AngleMod(bs->ideal_viewangles[i]);
		diff = AngleDifference(bs->viewangles[i], bs->ideal_viewangles[i]);
		disired_speed = diff * factor;
		bs->viewanglespeed[i] += (bs->viewanglespeed[i] - disired_speed);
		if (bs->viewanglespeed[i] > 180) bs->viewanglespeed[i] = maxchange;
		if (bs->viewanglespeed[i] < -180) bs->viewanglespeed[i] = -maxchange;
		anglespeed = bs->viewanglespeed[i];
		if (anglespeed > maxchange) anglespeed = maxchange;
		if (anglespeed < -maxchange) anglespeed = -maxchange;
		bs->viewangles[i] += anglespeed;
		bs->viewangles[i] = AngleMod(bs->viewangles[i]);
		bs->viewanglespeed[i] *= 0.45 * (1 - factor);
	}
	if (bs->viewangles[PITCH] > 180) bs->viewangles[PITCH] -= 360;
	trap_EA_View(bs->client, bs->viewangles);
}

/*
==============
BotInputToUserCommand
==============
*/
void BotInputToUserCommand(bot_input_t *bi, usercmd_t *ucmd, int delta_angles[3], int time, int useTime) {
	vec3_t angles, forward, right;
	short temp;
	int j;
	float f, r, u, m;
	//clear the whole structure
	memset(ucmd, 0, sizeof(usercmd_t));
	//
	//Com_Printf("dir = %f %f %f speed = %f\n", bi->dir[0], bi->dir[1], bi->dir[2], bi->speed);
	//the duration for the user command in milli seconds
	ucmd->serverTime = time;
	//
	if (bi->actionflags & ACTION_DELAYEDJUMP) {
		bi->actionflags |= ACTION_JUMP;
		bi->actionflags &= ~ACTION_DELAYEDJUMP;
	}
	//set the buttons
	if (bi->actionflags & ACTION_RESPAWN) ucmd->buttons = BUTTON_ATTACK;
	if (bi->actionflags & ACTION_ATTACK) ucmd->buttons |= BUTTON_ATTACK;
	if (bi->actionflags & ACTION_ALT_ATTACK) ucmd->buttons |= BUTTON_ALT_ATTACK;

	//[SaberSys]
	// Only send the saber-throw button while actually using a saber.
	// Dual-gun mode is no longer toggled from BUTTON_SABERTHROW, but keeping
	// this guard prevents stale bot saberthrow intent from affecting guns.
	if ((bi->actionflags & ACTION_SABERTHROW) && bi->weapon == WP_SABER)
	{
		ucmd->buttons |= BUTTON_SABERTHROW;
	}
	//[/SaberSys]
	
    if (bi->actionflags & ACTION_THERMALTHROW) ucmd->buttons |= BUTTON_THERMALTHROW;
    if (bi->actionflags & ACTION_BACKPACKROCKET) ucmd->buttons |= BUTTON_USE;
	
//	if (bi->actionflags & ACTION_TALK) ucmd->buttons |= BUTTON_TALK;
	if (bi->actionflags & ACTION_GESTURE) ucmd->buttons |= BUTTON_GESTURE;
	if (bi->actionflags & ACTION_USE) ucmd->buttons |= BUTTON_USE_HOLDABLE;
	if (bi->actionflags & ACTION_WALK) ucmd->buttons |= BUTTON_WALKING;

	if(bi->weapon == WP_SABER)
	{
		if (bi->actionflags & ACTION_FORCEPOWER) ucmd->buttons |= BUTTON_ATTACK;
	}
	else
	{
		if (bi->actionflags & ACTION_FORCEPOWER) ucmd->buttons |= BUTTON_FORCEPOWER;
	}
		

	//[TABBot]
	//RAFIXME:  This is a hack to fix the hack that Raven did
	if (bi->actionflags & ACTION_USE) ucmd->buttons |= BUTTON_USE;
	//[/TABBot]


	if (bi->actionflags & ACTION_GRAPPLE)
	{
		ucmd->buttons |= BUTTON_GRAPPLE;
	}

	if (useTime < level.time && Q_irand(1, 10) < 5)
	{ //for now just hit use randomly in case there's something useable around
		ucmd->buttons |= BUTTON_USE;
	}
#if 0
// Here's an interesting bit.  The bots in TA used buttons to do additional gestures.
// I ripped them out because I didn't want too many buttons given the fact that I was already adding some for JK2.
// We can always add some back in if we want though.
	if (bi->actionflags & ACTION_AFFIRMATIVE) ucmd->buttons |= BUTTON_AFFIRMATIVE;
	if (bi->actionflags & ACTION_NEGATIVE) ucmd->buttons |= BUTTON_NEGATIVE;
	if (bi->actionflags & ACTION_GETFLAG) ucmd->buttons |= BUTTON_GETFLAG;
	if (bi->actionflags & ACTION_GUARDBASE) ucmd->buttons |= BUTTON_GUARDBASE;
	if (bi->actionflags & ACTION_PATROL) ucmd->buttons |= BUTTON_PATROL;
	if (bi->actionflags & ACTION_FOLLOWME) ucmd->buttons |= BUTTON_FOLLOWME;
#endif //0

	if (bi->weapon == WP_NONE)
	{
#ifdef _DEBUG
//		Com_Printf("WARNING: Bot tried to use WP_NONE!\n");
#endif
		bi->weapon = WP_BRYAR_PISTOL;
	}

	//
	ucmd->weapon = bi->weapon;
	//set the view angles
	//NOTE: the ucmd->angles are the angles WITHOUT the delta angles
	ucmd->angles[PITCH] = ANGLE2SHORT(bi->viewangles[PITCH]);
	ucmd->angles[YAW] = ANGLE2SHORT(bi->viewangles[YAW]);
	ucmd->angles[ROLL] = ANGLE2SHORT(bi->viewangles[ROLL]);
	//subtract the delta angles
	for (j = 0; j < 3; j++) {
		temp = ucmd->angles[j] - delta_angles[j];
		ucmd->angles[j] = temp;
	}
	//NOTE: movement is relative to the REAL view angles
	//get the horizontal forward and right vector
	//get the pitch in the range [-180, 180]
	if (bi->dir[2]) angles[PITCH] = bi->viewangles[PITCH];
	else angles[PITCH] = 0;
	angles[YAW] = bi->viewangles[YAW];
	angles[ROLL] = 0;
	AngleVectors(angles, forward, right, NULL);
	//bot input speed is in the range [0, 400]
	bi->speed = bi->speed * 127 / 400;
	//set the view independent movement
		//set the view independent movement
	f = DotProduct(forward, bi->dir);
	r = DotProduct(right, bi->dir);
	u = fabs(forward[2]) * bi->dir[2];
	m = fabs(f);

	if (fabs(r) > m) {
		m = fabs(r);
	}

	if (fabs(u) > m) {
		m = fabs(u);
	}

	if (m > 0) {
		f *= bi->speed / m;
		r *= bi->speed / m;
		u *= bi->speed / m;
	}

	{
		int forwardMove = (int)f;
		int rightMove = (int)r;
		int upMove = (int)u;

		// Compose botlib route movement and explicit action movement in ints.
		// usercmd_t movement fields are signed chars; direct +=127 can wrap a
		// valid forward command into reverse movement on Win32.
		if (bi->actionflags & ACTION_MOVEFORWARD) forwardMove += 127;
		if (bi->actionflags & ACTION_MOVEBACK) forwardMove -= 127;
		if (bi->actionflags & ACTION_MOVELEFT) rightMove -= 127;
		if (bi->actionflags & ACTION_MOVERIGHT) rightMove += 127;
		if (bi->actionflags & ACTION_JUMP) upMove += 127;
		if (bi->actionflags & ACTION_CROUCH) upMove -= 127;

		// Scale both axes together so that slowing down preserves the steering angle.
		int cap = (bi->actionflags & ACTION_WALK) ? 46 : 127;
		int peak = abs(forwardMove) > abs(rightMove) ? abs(forwardMove) : abs(rightMove);
		if (peak > cap) {
			forwardMove = (int)roundf((float)forwardMove * cap / peak);
			rightMove = (int)roundf((float)rightMove * cap / peak);
		}

		ucmd->forwardmove = ClampChar(forwardMove);
		ucmd->rightmove = ClampChar(rightMove);
		ucmd->upmove = ClampChar(upMove);
	}

	//[BugFix20]
	//fixed problem with a bot's force power select not being treating properly by the pm code.
	ucmd->forcesel = bi->forcesel;
	//[/BugFix20]

	//
	//Com_Printf("forward = %d right = %d up = %d\n", ucmd.forwardmove, ucmd.rightmove, ucmd.upmove);
	//Com_Printf("ucmd->serverTime = %d\n", ucmd->serverTime);
}


// Read movement without issuing another botlib command or running button/RNG
// side effects. Keep the same direction/flag composition as the converter.
static qboolean BotInputHorizontalDirection(const bot_input_t *bi, vec3_t direction)
{
	vec3_t angles = {bi->dir[2] ? bi->viewangles[PITCH] : 0, bi->viewangles[YAW], 0};
	vec3_t forward, right;
	AngleVectors(angles, forward, right, NULL);
	float f = DotProduct(forward, bi->dir), r = DotProduct(right, bi->dir);
	const float u = fabsf(forward[2]) * bi->dir[2];
	const float magnitude = fmaxf(fabsf(f), fmaxf(fabsf(r), fabsf(u)));
	if (magnitude > 0) {
		f *= bi->speed * 127.0f / (400.0f * magnitude);
		r *= bi->speed * 127.0f / (400.0f * magnitude);
	}
	int fm = (int)f, rm = (int)r;
	if (bi->actionflags & ACTION_MOVEFORWARD) fm += 127;
	if (bi->actionflags & ACTION_MOVEBACK) fm -= 127;
	if (bi->actionflags & ACTION_MOVELEFT) rm -= 127;
	if (bi->actionflags & ACTION_MOVERIGHT) rm += 127;
	const int peak = abs(fm) > abs(rm) ? abs(fm) : abs(rm);
	const int cap = bi->actionflags & ACTION_WALK ? 46 : 127;
	if (peak > cap) {
		fm = (int)roundf((float)fm * cap / peak);
		rm = (int)roundf((float)rm * cap / peak);
	}
	angles[PITCH] = 0;
	AngleVectors(angles, forward, right, NULL);
	VectorScale(forward, ClampChar(fm), direction);
	VectorMA(direction, ClampChar(rm), right, direction);
	return VectorNormalize(direction) > 0.0f;
}

// ---------------------------------------------------------------------------
// OBP R69 shared teammate-congestion cache.
//
// R65 used two independent throttled level.maxclients scans: one for cluster
// spacing and one for personal space.  R69 performs one staggered scan and
// shares the result between both responses.  This also gives choke-point
// recovery a stable nearest teammate instead of two potentially different
// snapshots in the same input frame.
// ---------------------------------------------------------------------------
static void BotR69_UpdateCongestionCache(bot_state_t *bs)
{
    int clientNum;
    int i;
    int count = 0;
    int closestNum = -1;
    int combatClosestNum = -1;
    int combatSecondNum = -1;
    int combatCount = 0;
    float closestDistSq = 999999999.0f;
    float combatClosestDistSq = 999999999.0f;
    float combatSecondDistSq = 999999999.0f;
    vec3_t center;
    gentity_t *self;

    if (!bs)
        return;

    clientNum = bs->client;
    if (clientNum < 0 || clientNum >= MAX_CLIENTS)
        return;
    if (level.time < botR69CongestionScanNext[clientNum])
        return;

    // Stagger scans so 50-64 bots do not all walk the client table together.
    botR69CongestionScanNext[clientNum] = level.time +
        BOT_R69_CONGESTION_SCAN_BASE_MS +
        ((clientNum * 29) % BOT_R69_CONGESTION_SCAN_JITTER);

    botR69NearestMatePlusOne[clientNum] = 0;
    botR71CombatMatePlusOne[clientNum] = 0;
    botR72SecondCombatMatePlusOne[clientNum] = 0;
    botR72CombatMateCount[clientNum] = 0;
    botR69NearbyMateCount[clientNum] = 0;
    VectorClear(botR69ClusterCenter[clientNum]);

    self = &g_entities[clientNum];
    if (!self->inuse || !self->client)
        return;

    VectorClear(center);
    for (i = 0; i < level.maxclients; i++)
    {
        gentity_t *other = &g_entities[i];
        vec3_t d;
        float distSq;

        if (i == clientNum)
            continue;
        if (!other->inuse || !other->client)
            continue;
        if (other->health <= 0 || other->client->sess.sessionTeam == TEAM_SPECTATOR)
            continue;
        if (!OnSameTeam(self, other))
            continue;

        VectorSubtract(other->r.currentOrigin, bs->origin, d);
        d[2] = 0.0f;
        distSq = d[0] * d[0] + d[1] * d[1];

        // R71: reuse this exact teammate walk for fireteam awareness.  Dead
        // teammates are irrelevant to combat cooperation but remain excluded
        // only from this wider cache, preserving R69's close-spacing semantics.
        if (other->health > 0 &&
            distSq <= (BOT_R71_FIRETEAM_RADIUS * BOT_R71_FIRETEAM_RADIUS))
        {
            combatCount++;
            if (distSq < combatClosestDistSq)
            {
                combatSecondDistSq = combatClosestDistSq;
                combatSecondNum = combatClosestNum;
                combatClosestDistSq = distSq;
                combatClosestNum = i;
            }
            else if (distSq < combatSecondDistSq)
            {
                combatSecondDistSq = distSq;
                combatSecondNum = i;
            }
        }

        if (distSq > (BOT_CLUSTER_RADIUS * BOT_CLUSTER_RADIUS))
            continue;

        VectorAdd(center, other->r.currentOrigin, center);
        count++;

        if (distSq < closestDistSq)
        {
            closestDistSq = distSq;
            closestNum = i;
        }
    }

    botR69NearbyMateCount[clientNum] = count;
    if (count > 0)
    {
        VectorScale(center, 1.0f / (float)count, botR69ClusterCenter[clientNum]);
    }
    if (closestNum >= 0)
    {
        botR69NearestMatePlusOne[clientNum] = closestNum + 1;
    }
    if (combatClosestNum >= 0)
    {
        botR71CombatMatePlusOne[clientNum] = combatClosestNum + 1;
    }
    if (combatSecondNum >= 0)
    {
        botR72SecondCombatMatePlusOne[clientNum] = combatSecondNum + 1;
    }
    botR72CombatMateCount[clientNum] = combatCount;
}

// ---------------------------------------------------------------------------
// OBP R71 fireteam helper.  It consumes the wider mate result produced by the
// R69 congestion scan above.  No PVS/LOS/trace or additional client walk.
// ---------------------------------------------------------------------------
static gentity_t *BotR71_GetCombatMate(bot_state_t *bs, qboolean refreshCache)
{
    int clientNum;
    int mateNum;
    gentity_t *self;
    gentity_t *mate;

    if (!bs)
        return NULL;

    clientNum = bs->client;
    if (clientNum < 0 || clientNum >= MAX_CLIENTS)
        return NULL;

    if (refreshCache)
        BotR69_UpdateCongestionCache(bs);

    mateNum = botR71CombatMatePlusOne[clientNum] - 1;
    if (mateNum < 0 || mateNum >= level.maxclients || mateNum == clientNum)
        return NULL;

    self = &g_entities[clientNum];
    mate = &g_entities[mateNum];
    if (!self->inuse || !self->client || !mate->inuse || !mate->client ||
        mate->health <= 0 || !OnSameTeam(self, mate) ||
        DistanceSquared(bs->origin, mate->r.currentOrigin) >
            (BOT_R71_FIRETEAM_RADIUS * BOT_R71_FIRETEAM_RADIUS))
    {
        return NULL;
    }

    return mate;
}

// R71 movement cooperation: when two nearby bots have the same visible target,
// the nearer one remains the spearhead while the farther one keeps a lateral
// firing lane instead of both occupying the same forward line.  Existing R65
// weapon spacing still decides whether the spearhead advances; R66 danger and
// cliff handling run after this helper and therefore remain authoritative.
static qboolean BotR71_ApplySquadCombatCooperation(bot_state_t *bs, bot_input_t *bi,
    const vec3_t fwd, const vec3_t right)
{
    gentity_t *mate;
    bot_state_t *mateBs;
    vec3_t toMate;
    float mateSep;
    float mateForward;
    float mateRight;
    float selfEnemyDist;
    float mateEnemyDist;
    qboolean support;
    int mateNum;

    if (!bs || !bi || !BG_IsTeamGametype(g_gametype.integer) ||
        bs->client < 0 || bs->client >= MAX_CLIENTS ||
        !bs->currentEnemy || !bs->currentEnemy->client || !bs->frame_Enemy_Vis ||
        bs->beStill > level.time || bs->wpCamping ||
        bs->cur_ps.weapon == WP_SABER || bs->cur_ps.weapon == WP_MELEE ||
        bs->cur_ps.weapon == WP_STUN_BATON)
    {
        return qfalse;
    }

    // Recent damage should keep the bot fully evasive; R66 then handles danger.
    if (botLastHurtTime[bs->client] > level.time - 650)
        return qfalse;

    mate = BotR71_GetCombatMate(bs, qtrue);
    if (!mate)
        return qfalse;

    mateNum = mate->s.number;
    if (mateNum < 0 || mateNum >= MAX_CLIENTS)
        return qfalse;
    mateBs = botstates[mateNum];
    if (!mateBs || !mateBs->inuse || mateBs->currentEnemy != bs->currentEnemy)
        return qfalse;

    selfEnemyDist = Distance(bs->origin, bs->currentEnemy->client->ps.origin);
    mateEnemyDist = Distance(mate->r.currentOrigin, bs->currentEnemy->client->ps.origin);

    // First keep the pair from firing/moving out of the same exact lane.
    VectorSubtract(mate->r.currentOrigin, bs->origin, toMate);
    toMate[2] = 0.0f;
    mateSep = VectorNormalize(toMate);
    if (mateSep > 0.1f && mateSep < 180.0f)
    {
        mateForward = DotProduct(toMate, fwd);
        mateRight = DotProduct(toMate, right);
        if (mateForward > 0.45f)
        {
            if (mateSep < 104.0f)
                bi->actionflags &= ~ACTION_MOVEFORWARD;

            if (mateRight > 0.05f || (fabs(mateRight) <= 0.05f && bs->client > mateNum))
            {
                bi->actionflags |= ACTION_MOVELEFT;
                bi->actionflags &= ~ACTION_MOVERIGHT;
            }
            else
            {
                bi->actionflags |= ACTION_MOVERIGHT;
                bi->actionflags &= ~ACTION_MOVELEFT;
            }
        }
    }

    // Farther bot covers; close ties use client number for a stable assignment.
    support = (selfEnemyDist > mateEnemyDist + BOT_R71_SUPPORT_DELTA) ? qtrue : qfalse;
    if (fabs(selfEnemyDist - mateEnemyDist) <= BOT_R71_SUPPORT_DELTA)
        support = (bs->client > mateNum) ? qtrue : qfalse;

    if (support && selfEnemyDist >= BOT_R71_SUPPORT_MIN_ENEMY_DIST &&
        selfEnemyDist <= BOT_R71_SUPPORT_MAX_ENEMY_DIST)
    {
        int side = ((bs->client ^ mateNum) & 1) ? 1 : -1;
        bi->actionflags &= ~ACTION_MOVEFORWARD;
        if (side > 0)
        {
            bi->actionflags |= ACTION_MOVERIGHT;
            bi->actionflags &= ~ACTION_MOVELEFT;
        }
        else
        {
            bi->actionflags |= ACTION_MOVELEFT;
            bi->actionflags &= ~ACTION_MOVERIGHT;
        }
        return qtrue;
    }

    return qfalse;
}

// ---------------------------------------------------------------------------
// OBP R72 second cached fireteam mate.  This reads only state produced by the
// existing R69 congestion walk.  No client loop, trace, PVS or LOS work.
// ---------------------------------------------------------------------------
static gentity_t *BotR72_GetSecondCombatMate(bot_state_t *bs)
{
    int clientNum;
    int mateNum;
    gentity_t *self;
    gentity_t *mate;

    if (!bs)
        return NULL;

    clientNum = bs->client;
    if (clientNum < 0 || clientNum >= MAX_CLIENTS)
        return NULL;

    mateNum = botR72SecondCombatMatePlusOne[clientNum] - 1;
    if (mateNum < 0 || mateNum >= level.maxclients || mateNum == clientNum)
        return NULL;

    self = &g_entities[clientNum];
    mate = &g_entities[mateNum];
    if (!self->inuse || !self->client || !mate->inuse || !mate->client ||
        mate->health <= 0 || !OnSameTeam(self, mate) ||
        DistanceSquared(bs->origin, mate->r.currentOrigin) >
            (BOT_R71_FIRETEAM_RADIUS * BOT_R71_FIRETEAM_RADIUS))
    {
        return NULL;
    }

    return mate;
}

static qboolean BotR72_IsRangedFireteamMember(bot_state_t *memberBs, gentity_t *enemy)
{
    if (!memberBs || !memberBs->inuse || !enemy || !enemy->client ||
        memberBs->currentEnemy != enemy || !memberBs->frame_Enemy_Vis ||
        memberBs->cur_ps.weapon == WP_SABER || memberBs->cur_ps.weapon == WP_MELEE ||
        memberBs->cur_ps.weapon == WP_STUN_BATON)
    {
        return qfalse;
    }
    return qtrue;
}

/*
 * OBP R72 local fireteam pressure.
 *
 * Up to three ranged bots that already share the same visible target divide
 * themselves into one spearhead and one/two support lanes.  The spearhead is
 * chosen from existing distance/damage state; a recently hurt point bot gets
 * a temporary score penalty so a healthier support bot can take over rather
 * than all bots exposing simultaneously.  The spearhead only receives an
 * extra advance pulse while at least one support bot was actually firing in
 * the previous command, which creates a cheap cover/advance rhythm without a
 * visibility test or another teammate scan.
 */
static qboolean BotR72_ApplyFireteamPressure(bot_state_t *bs, bot_input_t *bi,
    const vec3_t right)
{
    gentity_t *mates[2];
    bot_state_t *memberBs[3];
    int memberNum[3];
    int memberCount = 1;
    int i;
    int selfSlot = 0;
    int spearheadSlot = 0;
    float spearheadScore;
    float selfEnemyDist;
    qboolean coveringFire = qfalse;
    int supportNums[2];
    int supportCount = 0;
    int side = 0;

    (void)right;

    if (!bs || !bi || !BG_IsTeamGametype(g_gametype.integer) ||
        bs->client < 0 || bs->client >= MAX_CLIENTS ||
        !bs->currentEnemy || !bs->currentEnemy->client || !bs->frame_Enemy_Vis ||
        bs->beStill > level.time || bs->wpCamping ||
        bs->cur_ps.weapon == WP_SABER || bs->cur_ps.weapon == WP_MELEE ||
        bs->cur_ps.weapon == WP_STUN_BATON)
    {
        return qfalse;
    }

    // Refresh only the existing staggered R69 cache.  Usually R71 has already
    // done this earlier in the same input frame, so this is O(1).
    BotR69_UpdateCongestionCache(bs);
    if (botR72CombatMateCount[bs->client] <= 0)
        return qfalse;

    memberBs[0] = bs;
    memberNum[0] = bs->client;
    mates[0] = BotR71_GetCombatMate(bs, qfalse);
    mates[1] = BotR72_GetSecondCombatMate(bs);

    for (i = 0; i < 2; i++)
    {
        int num;
        bot_state_t *mbs;

        if (!mates[i])
            continue;
        num = mates[i]->s.number;
        if (num < 0 || num >= MAX_CLIENTS || num == bs->client)
            continue;
        mbs = botstates[num];
        if (!BotR72_IsRangedFireteamMember(mbs, bs->currentEnemy))
            continue;

        memberBs[memberCount] = mbs;
        memberNum[memberCount] = num;
        memberCount++;
    }

    if (memberCount < 2)
        return qfalse;

    // Pick the point bot.  Distance is primary, recent damage temporarily
    // hands the point role to a healthier squadmate, and a 64-unit tie band
    // falls back to client number for stable non-oscillating assignment.
    spearheadScore = Distance(memberBs[0]->origin, bs->currentEnemy->client->ps.origin);
    if (botLastHurtTime[memberNum[0]] > level.time - BOT_R72_HURT_HANDOFF_MS)
        spearheadScore += BOT_R72_SPEARHEAD_HURT_PENALTY;

    for (i = 1; i < memberCount; i++)
    {
        float score = Distance(memberBs[i]->origin, bs->currentEnemy->client->ps.origin);
        if (botLastHurtTime[memberNum[i]] > level.time - BOT_R72_HURT_HANDOFF_MS)
            score += BOT_R72_SPEARHEAD_HURT_PENALTY;

        if (score < spearheadScore - BOT_R72_SPEARHEAD_TIE_BAND ||
            (fabs(score - spearheadScore) <= BOT_R72_SPEARHEAD_TIE_BAND &&
             memberNum[i] < memberNum[spearheadSlot]))
        {
            spearheadScore = score;
            spearheadSlot = i;
        }
    }

    for (i = 0; i < memberCount; i++)
    {
        if (memberNum[i] == bs->client)
            selfSlot = i;
        if (i == spearheadSlot)
            continue;

        supportNums[supportCount++] = memberNum[i];
        if (memberBs[i]->lastucmd.buttons & (BUTTON_ATTACK | BUTTON_ALT_ATTACK))
            coveringFire = qtrue;
    }

    selfEnemyDist = Distance(bs->origin, bs->currentEnemy->client->ps.origin);

    if (selfSlot == spearheadSlot)
    {
        // Do not create a suicidal charge.  R65 weapon spacing still owns the
        // close range; R72 only adds a bounded advance when a wing is firing.
        if (coveringFire &&
            botLastHurtTime[bs->client] <= level.time - BOT_R72_HURT_HANDOFF_MS &&
            selfEnemyDist >= BOT_R72_ADVANCE_MIN_ENEMY_DIST &&
            selfEnemyDist <= BOT_R72_ADVANCE_MAX_ENEMY_DIST)
        {
            bi->actionflags |= ACTION_MOVEFORWARD;
            bi->actionflags &= ~ACTION_MOVEBACK;
            return qtrue;
        }
        return qfalse;
    }

    if (selfEnemyDist < BOT_R72_SUPPORT_MIN_ENEMY_DIST ||
        selfEnemyDist > BOT_R72_SUPPORT_MAX_ENEMY_DIST)
    {
        return qfalse;
    }

    // Support lanes are deterministic.  With two supports the lower client
    // number takes the left lane and the other takes the right.  With one
    // support, parity against the spearhead keeps the pair stable.
    if (supportCount >= 2)
    {
        int low = supportNums[0] < supportNums[1] ? supportNums[0] : supportNums[1];
        side = (bs->client == low) ? -1 : 1;
    }
    else
    {
        side = ((bs->client ^ memberNum[spearheadSlot]) & 1) ? 1 : -1;
    }

    bi->actionflags &= ~ACTION_MOVEFORWARD;
    if (side < 0)
    {
        bi->actionflags |= ACTION_MOVELEFT;
        bi->actionflags &= ~ACTION_MOVERIGHT;
    }
    else
    {
        bi->actionflags |= ACTION_MOVERIGHT;
        bi->actionflags &= ~ACTION_MOVELEFT;
    }

    return qtrue;
}

// ---------------------------------------------------------------------------
// Cluster-level spacing: move away from the center of a blob of teammates.
// R69 consumes the shared cache instead of scanning all clients again.
// ---------------------------------------------------------------------------
qboolean BotAvoidTeamCluster(bot_state_t* bs, bot_input_t* bi,
    const vec3_t fwd, const vec3_t right)
{
    int clientNum;
    vec3_t horizVel;
    float speed;
    vec3_t away;
    float dotF, dotR;

    if (!bs || !bi)
        return qfalse;
    if ((bs->cur_ps.pm_flags & PMF_STUCK_TO_WALL) && BG_InLedgeMove(bs->cur_ps.legsAnim))
        return qfalse;

    clientNum = bs->client;
    if (clientNum < 0 || clientNum >= MAX_CLIENTS)
        return qfalse;

    VectorCopy(bs->cur_ps.velocity, horizVel);
    horizVel[2] = 0.0f;
    speed = VectorLength(horizVel);
    if (speed > BOT_SEPARATION_SLOWSPEED)
        return qfalse;

    BotR69_UpdateCongestionCache(bs);
    if (botR69NearbyMateCount[clientNum] < BOT_CLUSTER_MIN_TEAMMATES)
        return qfalse;

    VectorSubtract(bs->origin, botR69ClusterCenter[clientNum], away);
    away[2] = 0.0f;
    if (VectorNormalize(away) < 0.1f)
        return qfalse;

    dotF = DotProduct(away, fwd);
    dotR = DotProduct(away, right);

    if (dotF < -0.2f)
    {
        bi->actionflags |= ACTION_MOVEBACK;
        bi->actionflags &= ~ACTION_MOVEFORWARD;
    }
    else if (dotF > 0.3f && !(bi->actionflags & ACTION_MOVEBACK))
    {
        bi->actionflags |= ACTION_MOVEFORWARD;
    }

    if (dotR > 0.2f)
    {
        bi->actionflags |= ACTION_MOVERIGHT;
        bi->actionflags &= ~ACTION_MOVELEFT;
    }
    else if (dotR < -0.2f)
    {
        bi->actionflags |= ACTION_MOVELEFT;
        bi->actionflags &= ~ACTION_MOVERIGHT;
    }

    return qtrue;
}

// ---------------------------------------------------------------------------
// Personal-space / choke-point handling from the same R69 cache.
// The bot closer to the shared waypoint receives right-of-way; the farther bot
// yields.  A client-number tie-break keeps two equally placed bots from both
// choosing to back up at the same time.
// ---------------------------------------------------------------------------
qboolean BotAvoidTeammates(bot_state_t* bs, bot_input_t* bi,
    const vec3_t fwd, const vec3_t right)
{
    int clientNum;
    int closestNum;
    gentity_t *closest;
    vec3_t horizVel;
    vec3_t toMate;
    vec3_t away;
    float speed;
    float dist;
    float dotF, dotR;
    qboolean shouldYield = qfalse;

    if (!bs || !bi)
        return qfalse;
    if ((bs->cur_ps.pm_flags & PMF_STUCK_TO_WALL) && BG_InLedgeMove(bs->cur_ps.legsAnim))
        return qfalse;

    clientNum = bs->client;
    if (clientNum < 0 || clientNum >= MAX_CLIENTS)
        return qfalse;

    VectorCopy(bs->cur_ps.velocity, horizVel);
    horizVel[2] = 0.0f;
    speed = VectorLength(horizVel);
    if (speed > BOT_SEPARATION_SLOWSPEED)
        return qfalse;

    BotR69_UpdateCongestionCache(bs);
    closestNum = botR69NearestMatePlusOne[clientNum] - 1;
    if (closestNum < 0 || closestNum >= level.maxclients || closestNum == clientNum)
        return qfalse;

    closest = &g_entities[closestNum];
    if (!closest->inuse || !closest->client ||
        !OnSameTeam(&g_entities[clientNum], closest))
        return qfalse;

    VectorSubtract(closest->r.currentOrigin, bs->origin, toMate);
    toMate[2] = 0.0f;
    dist = VectorNormalize(toMate);
    if (dist < 0.1f || dist > BOT_PERSONAL_RADIUS)
        return qfalse;

    dotF = DotProduct(toMate, fwd);

    // Choke-point right-of-way: only one of two nose-to-tail bots yields.
    if (dotF > 0.35f && dist < 56.0f)
    {
        if (bs->wpCurrent)
        {
            float selfToWp = Distance(bs->origin, bs->wpCurrent->origin);
            float mateToWp = Distance(closest->r.currentOrigin, bs->wpCurrent->origin);

            if (mateToWp + BOT_DOOR_YIELD_TOLERANCE < selfToWp)
                shouldYield = qtrue;
            else if (fabs(mateToWp - selfToWp) <= BOT_DOOR_YIELD_TOLERANCE &&
                     clientNum > closestNum)
                shouldYield = qtrue;
        }
        else if (clientNum > closestNum)
        {
            shouldYield = qtrue;
        }
    }

    if (shouldYield)
    {
        bi->actionflags &= ~ACTION_MOVEFORWARD;
        if (dist < 40.0f)
            bi->actionflags |= ACTION_MOVEBACK;
    }

    VectorSubtract(bs->origin, closest->r.currentOrigin, away);
    away[2] = 0.0f;
    if (VectorNormalize(away) < 0.1f)
        return shouldYield;

    dotR = DotProduct(away, right);
    if (dotR > 0.12f)
    {
        bi->actionflags |= ACTION_MOVERIGHT;
        bi->actionflags &= ~ACTION_MOVELEFT;
    }
    else if (dotR < -0.12f)
    {
        bi->actionflags |= ACTION_MOVELEFT;
        bi->actionflags &= ~ACTION_MOVERIGHT;
    }
    else if (clientNum > closestNum)
    {
        bi->actionflags |= ACTION_MOVERIGHT;
        bi->actionflags &= ~ACTION_MOVELEFT;
    }
    else
    {
        bi->actionflags |= ACTION_MOVELEFT;
        bi->actionflags &= ~ACTION_MOVERIGHT;
    }

    return qtrue;
}


// OBP R66: immediate movement reaction using the already-cached danger entity.
// No entity scan, PVS test or trace is performed here. Cliff safety runs later
// in the input pipeline and can veto an unsafe dodge near a drop.
static qboolean BotR66_ApplyDangerDodge(bot_state_t *bs, bot_input_t *bi,
    const vec3_t fwd, const vec3_t right)
{
    gentity_t *danger;
    vec3_t away;
    float dist;
    float dotF, dotR;

    if (!bs || !bi)
        return qfalse;
    if ((bs->cur_ps.pm_flags & PMF_STUCK_TO_WALL) && BG_InLedgeMove(bs->cur_ps.legsAnim))
        return qfalse;

    danger = BotR66_GetCachedDanger(bs, qfalse);
    if (!danger)
        return qfalse;

    VectorSubtract(bs->origin, danger->r.currentOrigin, away);
    away[2] = 0.0f;
    dist = VectorNormalize(away);
    if (dist < 1.0f || dist > 700.0f)
        return qfalse;

    dotF = DotProduct(away, fwd);
    dotR = DotProduct(away, right);

    // Prefer a lateral dodge: it keeps the weapon generally pointed at the
    // fight while moving out of a projectile/explosion line. Resolve an almost
    // head-on threat deterministically so groups do not all dodge the same way.
    if (dotR > 0.12f || (fabs(dotR) <= 0.12f && (((level.time / 500) + bs->client) & 1)))
    {
        bi->actionflags |= ACTION_MOVERIGHT;
        bi->actionflags &= ~ACTION_MOVELEFT;
    }
    else
    {
        bi->actionflags |= ACTION_MOVELEFT;
        bi->actionflags &= ~ACTION_MOVERIGHT;
    }

    // Inside the likely blast radius, also translate directly away.
    if (dist < 300.0f)
    {
        if (dotF > 0.15f)
        {
            bi->actionflags |= ACTION_MOVEFORWARD;
            bi->actionflags &= ~ACTION_MOVEBACK;
        }
        else if (dotF < -0.15f)
        {
            bi->actionflags |= ACTION_MOVEBACK;
            bi->actionflags &= ~ACTION_MOVEFORWARD;
        }
    }

    return qtrue;
}

#define BOT_STUCK_SAMPLE_MS     350
#define BOT_STUCK_MINMOVE       10.0f
#define BOT_STUCK_TRIGGER_MS   1050
#define BOT_STUCK_HARD_MS      2450

static int BotR69_GetEscapeSide(bot_state_t *bs)
{
    int clientNum;

    if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS)
        return 1;

    clientNum = bs->client;
    if (level.time >= botR69EscapeUntil[clientNum] || botR69EscapeSide[clientNum] == 0)
    {
        int wpSalt = bs->wpCurrent ? bs->wpCurrent->index : 0;
        botR69EscapeSide[clientNum] = ((clientNum + wpSalt + (level.time / 1000)) & 1) ? 1 : -1;
        botR69EscapeUntil[clientNum] = level.time + BOT_R69_ESCAPE_HOLD_MS;
    }

    return botR69EscapeSide[clientNum];
}

static void BotR69_SetEscapeSide(bot_state_t *bs, bot_input_t *bi, int side)
{
    int clientNum;

    if (!bs || !bi || bs->client < 0 || bs->client >= MAX_CLIENTS)
        return;

    clientNum = bs->client;
    side = (side >= 0) ? 1 : -1;
    botR69EscapeSide[clientNum] = side;
    botR69EscapeUntil[clientNum] = level.time + BOT_R69_ESCAPE_HOLD_MS;

    if (side > 0)
    {
        bi->actionflags |= ACTION_MOVERIGHT;
        bi->actionflags &= ~ACTION_MOVELEFT;
    }
    else
    {
        bi->actionflags |= ACTION_MOVELEFT;
        bi->actionflags &= ~ACTION_MOVERIGHT;
    }
}

static void BotDetectAndRecoverStuck(bot_state_t *bs, bot_input_t *bi, const vec3_t fwd, const vec3_t right)
{
    int clientNum;
    int now;
    const int moveMask = (ACTION_MOVEFORWARD|ACTION_MOVEBACK|ACTION_MOVELEFT|ACTION_MOVERIGHT);
    qboolean wantsMove;

    if (!bs || !bi)
        return;

    clientNum = bs->client;
    now = level.time;
    if (clientNum < 0 || clientNum >= MAX_CLIENTS)
        return;

    // Do not fight ledge-hang, death, camping, scripted waits, or deliberate
    // R65 ranged-position holds.  The old route-presence test could call a bot
    // "stuck" even when it intentionally had no movement input.
    if (bs->cur_ps.pm_type == PM_DEAD ||
        ((bs->cur_ps.pm_flags & PMF_STUCK_TO_WALL) && BG_InLedgeMove(bs->cur_ps.legsAnim)) ||
        (bs->liftWaitWaypoint && bs->liftWaitUntil > now) ||
        bs->beStill > now || bs->wpCamping)
    {
        botStuckTime[clientNum] = 0;
        return;
    }

    wantsMove = ((bi->actionflags & moveMask) ||
        (bi->speed > 1.0f && VectorLengthSquared(bi->dir) > 0.0001f)) ? qtrue : qfalse;
    if (!wantsMove)
    {
        botStuckTime[clientNum] = 0;
        botLastSampleTime[clientNum] = now;
        VectorCopy(bs->origin, botLastPos[clientNum]);
        if (bs->wpCurrent)
        {
            botR69StuckWpIndex[clientNum] = bs->wpCurrent->index;
            botR69StuckWpDist[clientNum] = bs->frame_Waypoint_Len;
        }
        return;
    }

    // A moving elevator/lift is intentional lack of horizontal progress.  Do
    // not jump or step off it while it is carrying the bot.
    if (bs->cur_ps.groundEntityNum != ENTITYNUM_NONE &&
        bs->cur_ps.groundEntityNum < ENTITYNUM_MAX_NORMAL)
    {
        gentity_t *gnd = &g_entities[bs->cur_ps.groundEntityNum];
        if (gnd && gnd->s.eType == ET_MOVER)
        {
            if (gnd->s.pos.trType != TR_STATIONARY && VectorLength(gnd->s.pos.trDelta) > 1.0f)
            {
                botStuckTime[clientNum] = 0;
                botLastSampleTime[clientNum] = now;
                VectorCopy(bs->origin, botLastPos[clientNum]);
                return;
            }

            // A stationary mover can genuinely be jammed.  After a short wait,
            // step off with a stable side instead of alternating left/right.
            if (botStuckTime[clientNum] >= BOT_STUCK_TRIGGER_MS)
            {
                bi->actionflags &= ~(ACTION_MOVEFORWARD|ACTION_MOVELEFT|ACTION_MOVERIGHT);
                bi->actionflags |= ACTION_MOVEBACK;
                BotR69_SetEscapeSide(bs, bi, BotR69_GetEscapeSide(bs));
                bs->wpDestIgnoreTime = now + 800;
                bs->wpSeenTime = 0;
                return;
            }
        }
    }

    if (!botLastSampleTime[clientNum] || botLastSampleTime[clientNum] > now)
    {
        VectorCopy(bs->origin, botLastPos[clientNum]);
        botLastSampleTime[clientNum] = now;
        botStuckTime[clientNum] = 0;
        botR69StuckWpIndex[clientNum] = bs->wpCurrent ? bs->wpCurrent->index : -1;
        botR69StuckWpDist[clientNum] = bs->wpCurrent ? bs->frame_Waypoint_Len : 0.0f;
        return;
    }

    if (now - botLastSampleTime[clientNum] < BOT_STUCK_SAMPLE_MS)
        return;

    {
        vec3_t d;
        float moved;
        qboolean noRouteProgress = qfalse;

        VectorSubtract(bs->origin, botLastPos[clientNum], d);
        d[2] = 0.0f;
        moved = VectorLength(d);

        VectorCopy(bs->origin, botLastPos[clientNum]);
        botLastSampleTime[clientNum] = now;

        // Displacement alone misses a common failure: a bot can shuffle or
        // strafe against geometry without getting any closer to its waypoint.
        // Count that as a stall only when it is actually pressing forward and
        // not deliberately orbiting a visible close-range combat target.
        if (bs->wpCurrent)
        {
            const int wpIndex = bs->wpCurrent->index;
            const float wpDist = bs->frame_Waypoint_Len;
            const qboolean routeDriven =
                (!bs->currentEnemy || !bs->frame_Enemy_Vis || bs->frame_Enemy_Len > 900.0f) ? qtrue : qfalse;

            if (botR69StuckWpIndex[clientNum] != wpIndex)
            {
                botR69StuckWpIndex[clientNum] = wpIndex;
                botR69StuckWpDist[clientNum] = wpDist;
            }
            else
            {
                if (routeDriven && wantsMove &&
                    wpDist > (botR69StuckWpDist[clientNum] - BOT_R69_ROUTE_PROGRESS_EPS))
                {
                    noRouteProgress = qtrue;
                }
                botR69StuckWpDist[clientNum] = wpDist;
            }
        }
        else
        {
            botR69StuckWpIndex[clientNum] = -1;
            botR69StuckWpDist[clientNum] = 0.0f;
        }

        if (moved < BOT_STUCK_MINMOVE || noRouteProgress)
            botStuckTime[clientNum] += BOT_STUCK_SAMPLE_MS;
        else
            botStuckTime[clientNum] = 0;
    }

    if (botStuckTime[clientNum] < BOT_STUCK_TRIGGER_MS)
        return;

    // --- Recovery tier 1: geometry-aware de-jam. ---
    if (botStuckTime[clientNum] < BOT_STUCK_HARD_MS)
    {
        trace_t tr;
        vec3_t end;
        int escapeSide = BotR69_GetEscapeSide(bs);

        vec3_t travel;
        if (!BotInputHorizontalDirection(bi, travel))
            VectorCopy(fwd, travel);
        BotR69_SetEscapeSide(bs, bi, escapeSide);

        // Probe only after a genuine stall. Follow a walkable supporting
        // slope so its floor does not hide the actor/door/wall ahead. Extra
        // continuation traces are needed only when that floor is hit.
        // Aim can face the enemy or away from the waypoint. Trace the
        // incoming movement before recovery adds a strafe, so a teammate
        // ahead of a backpedalling bot is still treated as temporary traffic.
        VectorMA(bs->origin, 48.0f, travel, end);
        G_TraceWalkableSlope(&g_entities[clientNum], bs->origin, end,
                            MASK_PLAYERSOLID, &tr);
        if (tr.fraction < 1.0f && tr.entityNum == ENTITYNUM_WORLD &&
            tr.plane.normal[2] >= 0.0f && !(tr.contents & CONTENTS_BOTCLIP)) {
            trace_t obstruction;
            if (!G_FindCrowdStepWithTrace(&g_entities[clientNum], travel, 48, STEPSIZE * 2,
                    &obstruction) && obstruction.entityNum >= 0 &&
                obstruction.entityNum < ENTITYNUM_WORLD &&
                g_entities[obstruction.entityNum].client &&
                g_entities[obstruction.entityNum].health > 0) {
                // A step face can hide the actual queued actor. Classify the
                // obstruction reached by the real stepped hull, so recovery
                // does not jump onto that actor or discard a good stair route.
                tr = obstruction;
            }
        }

        if (tr.fraction < 1.0f && tr.entityNum >= 0 && tr.entityNum < ENTITYNUM_MAX_NORMAL)
        {
            gentity_t *hit = &g_entities[tr.entityNum];

            if (hit && hit->classname && !Q_strncmp(hit->classname, "func_", 5))
            {
                bi->actionflags |= ACTION_USE;
                bi->actionflags &= ~ACTION_JUMP;

                // Platforms/trains should be called/waited for, not fought.
                if (!Q_strncmp(hit->classname, "func_plat", 9) ||
                    !Q_strncmp(hit->classname, "func_train", 10))
                {
                    bi->actionflags &= ~(ACTION_MOVEFORWARD|ACTION_MOVEBACK|ACTION_MOVELEFT|ACTION_MOVERIGHT);
                    return;
                }
                // Doors/buttons: keep a stable side+forward pressure while USE
                // is pressed; this avoids the old repeated jump-at-door look.
            }
            else if (hit->client && hit->health > 0 && tr.entityNum != clientNum)
            {
                // A live body is temporary traffic, including behind NPCs.
                // The final shared solver owns its checked side/yield choice.
                // Its preserved incoming trafficIntent must remain the flow
                // direction: reporting this legacy layer's one-frame sidestep
                // as a new route made parallel queues look like counterflow.
                bi->actionflags &= ~(moveMask | ACTION_JUMP | ACTION_DELAYEDJUMP);
                bi->speed = 0;
                VectorClear(bi->dir);
                botStuckTime[clientNum] = 0;
                return;
            }
            else
            {
                // Static wall/corner: the collision-plane normal tells us which
                // side is open along the obstacle.  Keep that side for 700 ms.
                float wallSide = DotProduct(tr.plane.normal, right);
                if (wallSide > 0.12f)
                    escapeSide = 1;
                else if (wallSide < -0.12f)
                    escapeSide = -1;
                BotR69_SetEscapeSide(bs, bi, escapeSide);
            }
        }

        bi->actionflags |= ACTION_MOVEFORWARD;
        bi->actionflags &= ~ACTION_MOVEBACK;

        // Jump is now a late tier-1 tool rather than the first response to any
        // wall or closed door.  This retains lip/ramp recovery without making
        // bots repeatedly jump into vertical geometry.
        if (botStuckTime[clientNum] >= (BOT_STUCK_TRIGGER_MS + 700))
            bi->actionflags |= ACTION_JUMP;

        TrySwitchWPBranch(bs);
        return;
    }

    // --- Recovery tier 2: route re-acquisition. ---
    if (BotLiftRouteActive(bs) && botLiftDetours[clientNum].trafficDetour) {
        // The independent five-second monitor retains the failed directed leg;
        // do not discard its accepted path in this shorter local recovery tier.
        botStuckTime[clientNum] = 0;
        return;
    }

    if (!bs->wpDestination || !bs->wpCurrent)
    {
        bi->actionflags &= ~(ACTION_MOVEFORWARD|ACTION_MOVELEFT|ACTION_MOVERIGHT);
        bi->actionflags |= ACTION_MOVEBACK;
        BotR69_SetEscapeSide(bs, bi, BotR69_GetEscapeSide(bs));
        bi->actionflags |= ACTION_JUMP;

        bs->goalPosition[0] = bs->origin[0] + right[0] * (float)(BotR69_GetEscapeSide(bs) * 64);
        bs->goalPosition[1] = bs->origin[1] + right[1] * (float)(BotR69_GetEscapeSide(bs) * 64);
        bs->goalPosition[2] = bs->origin[2];

        botStuckTime[clientNum] = 0;
        return;
    }

    bs->wpDestIgnoreTime = now + 1500;
    bs->wpSeenTime = 0;

    if (!TrySwitchWPBranch(bs))
    {
        // Keep the strategic destination.  Drop only the bad local waypoint so
        // next AI frame re-acquires a nearby visible WP and continues toward
        // the same objective instead of forgetting the mission entirely.
        bs->wpCurrent = NULL;
        bs->wpTravelTime = 0;
        bs->destinationGrabTime = now + 800;
    }

    botStuckTime[clientNum] = 0;
    botR69StuckWpIndex[clientNum] = -1;
    botR69StuckWpDist[clientNum] = 0.0f;
}


// ---------------------------------------------------------------------------
// Jetpack handling
// ---------------------------------------------------------------------------

// Per-bot cooldown for jetpack "extra jump help" (ms)
static int botNextJetpackJump[MAX_CLIENTS];
// Per-bot "I am flying with jetpack" timer (ms timestamp)
static int botJetpackFlyUntil[MAX_CLIENTS];
static int    botJetpackRetryUntil[MAX_CLIENTS];


// ONE function: biases JUMP/CROUCH if we have a jetpack.
// - "Flight mode" = long sustained thrust (several seconds).
// - While flying:
//      * JUMP   = climb / maintain flight.
//      * CROUCH = avoid low ceilings / descend.
// - Jetpack is used to move along the path as well (not just vertical taps).
// - Gap safety still uses short JUMP pulses.

// ---------------------------------------------------------------------------
// Mobility helpers
// ---------------------------------------------------------------------------
static qboolean BotHasJetpack(const bot_state_t *bs)
{
	return (bs && (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))) ? qtrue : qfalse;
}
// cur_ps is an AI snapshot and can lag a native item activation.
static qboolean BotJetpackOwnsMovement(const bot_state_t *bs)
{
    if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS)
        return qfalse;
    const gclient_t *client = g_entities[bs->client].client;
    return client && (client->jetPackOn || client->ps.pm_type == PM_JETPACK ||
        (client->ps.eFlags & (EF_JETPACK_ACTIVE | EF_JETPACK_FLAMING)));
}

static qboolean BotJetpackCanStart(gentity_t *self)
{
    if (!self || !self->client || self->health <= 0)
        return qfalse;
    const gclient_t *client = self->client;
    const playerState_t *ps = &client->ps;
    // Match the native jetpack item handler and existing authored-route
    // eligibility. BG_IsItemSelectable deliberately hides the jetpack from
    // inventory cycling, so G_ItemUsable would reject every launch here.
    // Native flight physics still uses the learned skill rank.
    return (ps->stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK)) &&
        ps->stats[STAT_HEALTH] > 0 && ps->jetpackFuel >= 5 && !(ps->eFlags & EF_DEAD) &&
        (ps->pm_type == PM_NORMAL || ps->pm_type == PM_JETPACK) &&
        !client->noclip && !self->m_pVehicle && !ps->m_iVehicleNum &&
        client->jetPackToggleTime < level.time &&
        ps->fd.forceGripBeingGripped < level.time && !ps->fallingToDeath &&
        !BG_InGrappleMove(ps->torsoAnim);
}

static qboolean BotHasGrapple(const bot_state_t *bs)
{
	return (bs && (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_GRAPPLE))) ? qtrue : qfalse;
}
static qboolean BotHasForceJump(const bot_state_t *bs)
{
	return (bs &&
		(bs->cur_ps.fd.forcePowersKnown & (1 << FP_LEVITATION)) &&
		bs->cur_ps.fd.forcePowerLevel[FP_LEVITATION] > 0) ? qtrue : qfalse;
}

// Preserve a real Force-jump request through ground steering without granting
// a cliff exemption merely because the bot knows Levitation. The final swept
// landing proof still decides whether a requested ground takeoff is safe.
qboolean PM_InKnockDown(playerState_t *ps);
static qboolean BotForceTraversalActive(const bot_state_t *bs)
{
    if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS)
        return qfalse;
    gentity_t *self = &g_entities[bs->client];
    if (!self->client || self->health <= 0)
        return qfalse;
    playerState_t *ps = &self->client->ps;
    const int rank = ps->fd.forcePowerLevel[FP_LEVITATION];
    if (ps->pm_type != PM_NORMAL || ps->stats[STAT_HEALTH] <= 0 ||
        !(ps->fd.forcePowersKnown & (1 << FP_LEVITATION)) ||
        rank <= FORCE_LEVEL_0 || rank >= NUM_FORCE_POWER_LEVELS ||
        self->client->noclip || self->m_pVehicle || ps->m_iVehicleNum ||
        ps->gravity <= 0 || self->waterlevel > 1 ||
        ps->fd.forceGripBeingGripped >= level.time ||
        ps->forceHandExtend == HANDEXTEND_KNOCKDOWN ||
        ps->forceHandExtend == HANDEXTEND_PRETHROWN ||
        ps->forceHandExtend == HANDEXTEND_POSTTHROWN || PM_InKnockDown(ps) ||
        BG_InRoll(ps, ps->legsAnim) ||
        !BG_CanUseFPNow(g_gametype.integer, ps, level.time, FP_LEVITATION))
        return qfalse;
    if (ps->groundEntityNum == ENTITYNUM_NONE &&
        ((ps->fd.forcePowersActive & (1 << FP_LEVITATION)) || ps->forceJumpFlip ||
        ((ps->pm_flags & PMF_JUMP_HELD) && ps->velocity[2] > 0)))
        return qtrue;
    if (ps->fd.forcePower < FATIGUE_JUMP || BG_InSpecialJump(ps->legsAnim) ||
        BG_SaberInSpecial(ps->saberMove) || BG_SaberInSpecialAttack(ps->legsAnim))
        return qfalse;
    return bs->jumpHoldTime > level.time || bs->forceJumpChargeTime > level.time ||
        bs->forceJumping > level.time ||
        (bs->jumpTime > level.time && bs->jDelay <= level.time);
}

static qboolean BotJetpackHasHorizontalIntent(const bot_input_t *bi)
{
	vec3_t flatDir;

	if (!bi)
		return qfalse;

	if (bi->actionflags & (ACTION_MOVEFORWARD|ACTION_MOVEBACK|ACTION_MOVELEFT|ACTION_MOVERIGHT))
		return qtrue;

	VectorCopy(bi->dir, flatDir);
	flatDir[2] = 0.0f;
	if (VectorLength(flatDir) > 0.1f && bi->speed > 40.0f)
		return qtrue;

	return qfalse;
}

static qboolean BotJetpackRouteDir(bot_state_t *bs, vec3_t outDir)
{
	vec3_t target;

	if (!bs || !outDir)
		return qfalse;

	VectorClear(outDir);

	if (bs->wpCurrent)
	{
		VectorCopy(bs->wpCurrent->origin, target);
	}
	else if (bs->wpDestination)
	{
		VectorCopy(bs->wpDestination->origin, target);
	}
	else
	{
		VectorCopy(bs->goalPosition, target);
	}

	VectorSubtract(target, bs->origin, outDir);
	outDir[2] = 0.0f;
	if (VectorNormalize(outDir) > 0.1f)
		return qtrue;

	/* Last resort: if no waypoint/goal route is available during flight, keep
	 * moving toward a visible enemy rather than hovering in place. Normal route
	 * movement always wins above. */
	if (bs->currentEnemy && bs->currentEnemy->client && bs->currentEnemy->health > 0 && bs->frame_Enemy_Vis)
	{
		VectorSubtract(bs->currentEnemy->client->ps.origin, bs->origin, outDir);
		outDir[2] = 0.0f;
		if (VectorNormalize(outDir) > 0.1f)
			return qtrue;
	}

	return qfalse;
}

static void BotJetpackEnsureRouteMovement(bot_state_t *bs, bot_input_t *bi)
{
	vec3_t routeDir;

	if (!bs || !bi)
		return;

	/* Do not override normal route/combat movement. This only prevents the
	 * sustained jetpack window from becoming vertical-only when another system
	 * failed to provide horizontal movement this frame. */
	if (BotJetpackHasHorizontalIntent(bi))
		return;

	if (!BotJetpackRouteDir(bs, routeDir))
		return;

	VectorCopy(routeDir, bi->dir);
	bi->dir[2] = 0.0f;
	if (bi->speed < 280.0f)
		bi->speed = 400.0f;
}

static qboolean BotEnsureJetpackOn(bot_state_t *bs, gentity_t *self)
{
    if (!bs || !self || !self->client)
        return qfalse;
    if (self->client->jetPackOn)
        return qtrue;
    // First leave the floor using ordinary jumping. Starting PM_JETPACK on
    // grounded feet makes native PM_GroundTrace switch it off before thrust.
    if (self->client->ps.groundEntityNum != ENTITYNUM_NONE ||
        !BotJetpackCanStart(self))
        return qfalse;

    // EA input was already retrieved for this update. Activate through the
    // native item handler while airborne instead of emitting a late EA_Use
    // pulse that can be reset by the next think. Observe actual success.
    ItemUse_Jetpack(self);
    return self->client->jetPackOn;
}


static float BotMeasureHeadroom(bot_state_t *bs, gentity_t *self)
{
	vec3_t start, end;
	trace_t trUp;
	int clientNum;

	if (!bs || !self || !self->client)
		return 0.0f;

	clientNum = bs->client;
	// Sweep the actual body hull from its origin. Moving a full hull to eye
	// height first counts the upper body twice and can begin inside a ceiling.
	VectorCopy(self->client->ps.origin, start);

	VectorCopy(start, end);
	end[2] += BOT_JP_UP_TRACE;

	trap_Trace(&trUp, start, self->r.mins, self->r.maxs, end, clientNum, MASK_PLAYERSOLID);

	if (trUp.startsolid || trUp.allsolid)
		return 0.0f;
	if (trUp.fraction < 1.0f)
		return trUp.endpos[2] - start[2];

	return BOT_JP_UP_TRACE;
}

static float BotMeasureGroundDist(bot_state_t *bs, gentity_t *self)
{
	vec3_t startG, endG;
	trace_t trDown;
	int clientNum;

	if (!bs || !self || !self->client)
		return BOT_DROP_TRACE_DEPTH;

	clientNum = bs->client;
	VectorCopy(self->client->ps.origin, startG);
	VectorCopy(startG, endG);
	endG[2] -= BOT_DROP_TRACE_DEPTH;

	trap_Trace(&trDown, startG, self->r.mins, self->r.maxs, endG, clientNum, MASK_PLAYERSOLID);

	if (trDown.fraction < 1.0f)
		return startG[2] - trDown.endpos[2];

	return BOT_DROP_TRACE_DEPTH;
}


// ---------------------------------------------------------------------------
// Waypoint decisiveness helpers
// ---------------------------------------------------------------------------
static void BotCommitToWaypoint(bot_state_t *bs, int wpIndex)
{
	int clientNum, now;

	if (!bs) return;
	clientNum = bs->client;
	if (clientNum < 0 || clientNum >= MAX_CLIENTS) return;

	now = level.time;

	// If we're already committed and still within the window, don't change.
	if (botWPCommitUntil[clientNum] > now && botWPCommitIndex[clientNum] == wpIndex)
		return;

	// Remember previous commit to help avoid ping-pong switching.
	botPrevWPCommitIndex[clientNum] = botWPCommitIndex[clientNum];
	botWPCommitIndex[clientNum] = wpIndex;
	{
		const bot_nav_profile_t navp = BotNavProfile(bs);
		botWPCommitUntil[clientNum] = now + navp.wpCommitMS;
	}

	// Track wp oscillation (A<->B ping-pong) so we can force reroutes on bad spots.
	botPrevWPVisited[clientNum] = botLastWPVisited[clientNum];
	botLastWPVisited[clientNum] = wpIndex;

	if (botPrevWPVisited[clientNum] == wpIndex &&
	    (now - botLastWPSwitchTime[clientNum]) < 1500)
	{
		botWPPingPongCount[clientNum]++;
	}
	else
	{
		botWPPingPongCount[clientNum] = 0;
	}
	botLastWPSwitchTime[clientNum] = now;

	// Reset progress tracking
	botWPLastProgressTime[clientNum] = now;
	botWPLastProgressDist[clientNum] = bs->frame_Waypoint_Len;
}

static qboolean BotIsCommittedToCurrentWP(bot_state_t *bs)
{
	int clientNum;
	if (!bs) return qfalse;
	clientNum = bs->client;
	if (clientNum < 0 || clientNum >= MAX_CLIENTS) return qfalse;

	if (!bs->wpCurrent) return qfalse;
	return (botWPCommitUntil[clientNum] > level.time && botWPCommitIndex[clientNum] == bs->wpCurrent->index) ? qtrue : qfalse;
}


// Returns true if the bot is standing on (or immediately over) a mover such as an elevator/lift.
// R53: groundEntityNum is authoritative while grounded.  Avoid a redundant 24-unit
// box trace for the overwhelmingly common world/static-ground case; only fall back
// to the trace while airborne or when the support entity is otherwise unresolved.
static qboolean BotOnMover(bot_state_t *bs)
{
    int groundNum;

    if (!bs) return qfalse;

    groundNum = bs->cur_ps.groundEntityNum;

    if (groundNum != ENTITYNUM_NONE)
    {
        // World geometry is never a mover.  This is the normal grounded-bot path
        // and therefore avoids one collision trace per bot per server frame.
        if (groundNum == ENTITYNUM_WORLD)
            return qfalse;

        if (groundNum >= 0 && groundNum < ENTITYNUM_MAX_NORMAL)
        {
            gentity_t *gnd = &g_entities[groundNum];

            if (gnd->s.eType == ET_MOVER)
                return qtrue;

            // Preserve the legacy short-trace behavior for func_* supports whose
            // entity type is not ET_MOVER.
            if (gnd->classname && !Q_strncmp(gnd->classname, "func_", 5))
                return qtrue;

            // We already know exactly what supports the bot.  A second downward
            // trace cannot improve the mover decision for this frame.
            return qfalse;
        }
    }

    // Airborne/unresolved fallback: retain the proven R52 trace behavior.
    {
        trace_t tr;
        vec3_t start, end;

        VectorCopy(bs->origin, start);
        VectorCopy(bs->origin, end);
        end[2] -= 24.0f;

        trap_Trace(&tr, start,
                   g_entities[bs->client].r.mins,
                   g_entities[bs->client].r.maxs,
                   end, bs->client, MASK_SOLID);

        if (tr.fraction < 1.0f &&
            tr.entityNum >= 0 &&
            tr.entityNum < ENTITYNUM_MAX_NORMAL)
        {
            gentity_t *ent = &g_entities[tr.entityNum];
            if (ent->s.eType == ET_MOVER)
                return qtrue;

            if (ent->classname && !Q_strncmp(ent->classname, "func_", 5))
                return qtrue;
        }
    }

    return qfalse;
}

// If we are not making progress toward the current WP for a while, allow reroute.
static qboolean BotWaypointProgressStalled(bot_state_t *bs)
{
	int clientNum, now;
	float dist;
	bot_nav_profile_t navp;

	if (!bs) return qfalse;
	clientNum = bs->client;
	if (clientNum < 0 || clientNum >= MAX_CLIENTS) return qfalse;
	navp = BotNavProfile(bs);

	now = level.time;
	if (!bs->wpCurrent) return qfalse;

	// Only check periodically
	if (now - botWPLastProgressTime[clientNum] < navp.wpProgressCheckMS)
		return qfalse;

	dist = bs->frame_Waypoint_Len;

	// If we're ping-ponging between waypoints, treat it as a stall quickly.
	if (botWPPingPongCount[clientNum] >= 3)
	{
		botWPLastProgressTime[clientNum] = now;
		botWPLastProgressDist[clientNum] = dist;
		return qtrue;
	}



    // Riding a lift/mover often looks like "no progress" in pure distance terms.
    // Do not treat this as a path stall; keep the commitment and wait it out.
    {
        const qboolean onMover = BotOnMover(bs);

        if (onMover)
        {
            botWPLastProgressTime[clientNum] = now;
            botWPLastProgressDist[clientNum] = dist;
            return qfalse;
        }

	    // Vertical failure helper:
	    // If the current waypoint is significantly above us, and we're not gaining height,
	    // treat it as stalled sooner so we can branch/reroute (helps with jump/ledge failures).
	    {
		    const float wpZ = bs->wpCurrent->origin[2];
		    const float dz = fabs(bs->origin[2] - wpZ);

		    if (dz > 48.0f && bs->origin[2] < wpZ)
		{
			// If we're not moving upward at all, we likely failed the jump/ledge.
			if (fabs(bs->cur_ps.velocity[2]) < 10.0f)
			{
				botWPLastProgressTime[clientNum] = now;
				botWPLastProgressDist[clientNum] = dist;
				return qtrue;
			}
		    }
	    }
    }

	// If distance hasn't improved meaningfully, consider it stalled.
	if (dist > (botWPLastProgressDist[clientNum] - navp.wpProgressEps))
	{
		botWPLastProgressTime[clientNum] = now;
		botWPLastProgressDist[clientNum] = dist;
		return qtrue;
	}

	botWPLastProgressTime[clientNum] = now;
	botWPLastProgressDist[clientNum] = dist;
	return qfalse;
}

void BotHandleJetpack(bot_state_t* bs, bot_input_t* bi, const vec3_t fwd)
{
	int        clientNum;
	gentity_t* self;
	int        now;

	if (!bs || !bi)
		return;

	clientNum = bs->client;
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
		return;

	self = &g_entities[clientNum];
	if (!self || !self->client)
		return;

	// Dead? no flying.
	if (bs->cur_ps.pm_type == PM_DEAD)
		return;

	// Must own jetpack item
	if (!(bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK)))
		return;





	now = level.time;


	// Throttle start attempts a bit so we don't flicker.
	if (botJetpackRetryUntil[clientNum] > now)
	{
		// still allow existing flight window to control vertical
	}
	// --------------------------------------------------
	// 0) Measure headroom / ground distance.
	//    Shared with cliff safety so indoor jetpack logic stays conservative.
	// --------------------------------------------------
	float headroom = BotMeasureHeadroom(bs, self);
	float groundDist = BotMeasureGroundDist(bs, self);

	// --------------------------------------------------
	// 1) Already in flight mode? Sustain flight:
	//    - default: hold JUMP
	//    - if roof close: use CROUCH to avoid ceiling / descend
	// --------------------------------------------------
// 1) Already in flight mode? Sustain flight:
//    Use ground + ceiling distance to stay in a nice corridor:
//    - If very close to ceiling  → crouch (go down).
//    - Else if very close to floor → jump (go up).
//    - Else if mid-range         → usually no vertical input (cruise),
//                                  but allow gentle climb if we’re low.
// 1) Already in flight mode? Sustain flight:
//    While in flight, we basically HOLD JUMP unless the ceiling is too close.
//    This keeps bots airborne instead of bouncing on the ground.
if (botJetpackFlyUntil[clientNum] > now)
{
    qboolean wantClimb = qfalse;
    float targetDz = 0.0f;

    // Only control vertical thrust here. Do not clear or replace
    // horizontal route/combat movement: sustained jetpack flight should
    // move along the normal bot path, not hover in place.
    bi->actionflags &= ~ACTION_JUMP;
    bi->actionflags &= ~ACTION_CROUCH;

    BotEnsureJetpackOn(bs, self);

    if (bs->wpCurrent)
    {
        targetDz = bs->wpCurrent->origin[2] - bs->origin[2];
    }
    else if (bs->wpDestination)
    {
        targetDz = bs->wpDestination->origin[2] - bs->origin[2];
    }
    else if (bs->currentEnemy && bs->currentEnemy->client && bs->currentEnemy->health > 0)
    {
        targetDz = bs->currentEnemy->r.currentOrigin[2] - bs->origin[2];
    }

    if (targetDz > BOT_JP_VERTICAL_DELTA_ENEMY)
    {
        wantClimb = qtrue;
    }

    if (headroom < 36.0f)
    {
        // Too close to the roof: stop climbing and descend slightly.
        bi->actionflags |= ACTION_CROUCH;
    }
    else if (headroom > BOT_JP_MIN_HEADROOM &&
        (groundDist < 192.0f || bs->cur_ps.velocity[2] < 40.0f || wantClimb))
    {
        /* Maintain flight, not just a single hop.  A small positive vertical
         * command keeps PM_JETPACK from settling back to the floor, but the
         * headroom gate prevents indoor ceiling grinding. */
        bi->actionflags |= ACTION_JUMP;
    }

    BotJetpackEnsureRouteMovement(bs, bi);
    return;
}





	// --------------------------------------------------
	// Not in flight mode → maybe start one, or do gap-safety hop.
	// --------------------------------------------------

	// Direction we’re moving in (horizontal only)
	vec3_t horizVel;
	float  speed;
	VectorCopy(bs->cur_ps.velocity, horizVel);
	horizVel[2] = 0.0f;
	speed = VectorLength(horizVel);

	// --------------------------------------------------
	// 2) Enemy logic: use jetpack to chase enemy along path
	//    and to reach higher ground if needed.
	// --------------------------------------------------
	if (bs->currentEnemy && bs->currentEnemy->client && bs->currentEnemy->health > 0)
	{
		float dz = bs->currentEnemy->r.currentOrigin[2] - bs->origin[2];
		float dist = Distance(bs->origin, bs->currentEnemy->r.currentOrigin);

		// Conditions to start sustained flight:
		//  - Enemy significantly above us, OR
		//  - Enemy fairly far away (use jetpack to close distance along path),
		//  and we are not under an extremely tiny ceiling.
		if (headroom > 24.0f &&
			((dz > BOT_JP_VERTICAL_DELTA_ENEMY) ||
				(dist > 800.0f && dist < 2500.0f)))
		{
			// Combat flight: long burst (do NOT use skill level).
			{
				int duration = 8500;
				if (bs->settings.botType == BOT_TAB) { duration = 10500; }
				else if (bs->settings.botType == BOT_HYBRID) { duration = 9500; }
				else if (bs->settings.botType == BOT_AOTC) { duration = 8000; }

				botJetpackFlyUntil[clientNum] = now + duration;
				// Ensure jetpack is actually on without accidentally toggling it off.
				BotEnsureJetpackOn(bs, self);
			}

			// First frame: if we have some headroom, start climbing.
			if (headroom > 32.0f)
			{
				bi->actionflags |= ACTION_JUMP;
			}
			BotJetpackEnsureRouteMovement(bs, bi);
			return;
		}
	}

	// --------------------------------------------------

	// --------------------------------------------------
	// 2b) Waypoint stall recovery: if our current waypoint is significantly above us
	//     and we are not making progress, use jetpack as an "unstick" tool.
	// --------------------------------------------------
	if (bs->wpCurrent && headroom > 24.0f && now > botJetpackRetryUntil[clientNum])
	{
		float dzWP = bs->wpCurrent->origin[2] - bs->origin[2];
		if (dzWP > 96.0f && BotWaypointProgressStalled(bs))
		{
			int duration = 5200;
			if (bs->settings.botType == BOT_TAB) { duration = 7200; }
			else if (bs->settings.botType == BOT_HYBRID) { duration = 6200; }
			else if (bs->settings.botType == BOT_AOTC) { duration = 5600; }

			botJetpackFlyUntil[clientNum] = now + duration;
			botJetpackRetryUntil[clientNum] = now + 1200;
			BotEnsureJetpackOn(bs, self);
			bi->actionflags |= ACTION_JUMP;
			BotJetpackEnsureRouteMovement(bs, bi);
			return;
		}
	}


	// --------------------------------------------------
	// 2c) Route travel: use the jetpack proactively for long or upward
	//     waypoint movement.  This preserves the normal route direction; it
	//     only adds sustained vertical thrust when there is enough headroom.
	// --------------------------------------------------
	if (headroom > BOT_JP_MIN_HEADROOM && now > botJetpackRetryUntil[clientNum] &&
		(bs->wpCurrent || bs->wpDestination))
	{
		vec3_t target, delta;
		float routeLen, routeDz;

		if (bs->wpCurrent)
			VectorCopy(bs->wpCurrent->origin, target);
		else
			VectorCopy(bs->wpDestination->origin, target);

		VectorSubtract(target, bs->origin, delta);
		routeDz = delta[2];
		delta[2] = 0.0f;
		routeLen = VectorLength(delta);

		if (routeLen > BOT_JP_TRAVEL_MIN_LEN || routeDz > BOT_JP_TRAVEL_MIN_DZ ||
			(bs->cur_ps.groundEntityNum == ENTITYNUM_NONE && bs->cur_ps.velocity[2] < -80.0f))
		{
			int duration = 6500;
			if (bs->settings.botType == BOT_TAB) { duration = 9000; }
			else if (bs->settings.botType == BOT_HYBRID) { duration = 7800; }
			else if (bs->settings.botType == BOT_AOTC) { duration = 6200; }

			botJetpackFlyUntil[clientNum] = now + duration;
			botJetpackRetryUntil[clientNum] = now + BOT_JP_RETRY_COOLDOWN;
			BotEnsureJetpackOn(bs, self);

			if (routeDz > 24.0f || groundDist < 192.0f || bs->cur_ps.velocity[2] < 40.0f)
				bi->actionflags |= ACTION_JUMP;

			BotJetpackEnsureRouteMovement(bs, bi);
			return;
		}
	}


	// 3) Big drop / gap ahead while moving → short hop
	//     (safety logic; not a full flight mode)
	// --------------------------------------------------
	if (speed > 80.0f && DotProduct(horizVel, fwd) > 0.0f)
	{
		vec3_t  checkOrigin, start, endDown;
		trace_t trDrop;
		float   dropHeight;

		VectorMA(bs->origin, BOT_DROP_CHECK_DIST, fwd, checkOrigin);
		VectorCopy(checkOrigin, start);
		start[2] += 16.0f;
		VectorCopy(start, endDown);
		endDown[2] -= BOT_DROP_TRACE_DEPTH;

		trap_Trace(&trDrop, start, self->r.mins, self->r.maxs,
			endDown, clientNum, MASK_PLAYERSOLID);

		if (trDrop.fraction == 1.0f)
		{
			dropHeight = BOT_JP_GAP_MIN_DROP + 1.0f; // no ground
		}
		else
		{
			dropHeight = start[2] - trDrop.endpos[2];
		}

		if (dropHeight > BOT_JP_GAP_MIN_DROP)
		{
			// Single pulse: hop over, let pmove + jetpack physics handle it.
			if (bs->cur_ps.groundEntityNum == ENTITYNUM_NONE || botNextJetpackJump[clientNum] <= now)
			{
				bi->actionflags |= ACTION_JUMP;
				botNextJetpackJump[clientNum] = now + BOT_JP_HELP_INTERVAL;
			}
			return;
		}
	}

	// --------------------------------------------------
	// 4) Idle / general locomotion: sometimes fly along path
	//    when there is decent headroom.
	// --------------------------------------------------
	if (!bs->currentEnemy)
	{
		// Frequent travel/idle flight while moving, as long as we have headroom.
		if (headroom > BOT_JP_MIN_HEADROOM &&
			(speed > 60.0f || bs->wpCurrent || bs->wpDestination) &&
			Q_irand(0, 1000) < 180) // ~18% chance per think
		{
			// Idle / travel flight: ~2–4 seconds.
			int duration = 12000 + Q_irand(0, 12000);

			botJetpackFlyUntil[clientNum] = now + duration;
			botJetpackRetryUntil[clientNum] = now + BOT_JP_RETRY_COOLDOWN;
			BotEnsureJetpackOn(bs, self);

			// Start by climbing a bit if we can.
			if (headroom > BOT_JP_MIN_HEADROOM)
			{
				bi->actionflags |= ACTION_JUMP;
			}
			BotJetpackEnsureRouteMovement(bs, bi);
			return;
		}
	}

	// Otherwise, let normal movement/AI decide about jump/crouch.
}





// ---------------------------------------------------------------------------
// Grapple handling
// ---------------------------------------------------------------------------

// Per-bot cooldown for grapple decisions (ms)
static int botNextGrappleDecision[MAX_CLIENTS];
// Per-bot grapple "start time" for current hook
static int botGrappleStartTime[MAX_CLIENTS];
// Per-bot cooldown between actual grapple uses
static int botGrappleUseCooldownUntil[MAX_CLIENTS];
static int    botGrappleRetryUntil[MAX_CLIENTS];

// Grapple state
static qboolean botGrappleActive[MAX_CLIENTS];   // currently being pulled to a hook
static vec3_t   botGrapplePoint[MAX_CLIENTS];    // stored hook point
static int      botGrapplePassiveSince[MAX_CLIENTS]; // grounded/tight hook without real lift


static int botNextGrappleGapDecision[MAX_CLIENTS];

// A hook pointer can outlive its entity slot. Only a live, owned hook counts
// as traversal; item ownership or an expired AI request does not reserve motion.
static qboolean BotGrappleHasLiveHook(const gentity_t *self)
{
    if (!self || !self->client)
        return qfalse;
    const gentity_t *hook = self->client->hook;
    if (!hook || !hook->inuse || !hook->classname || Q_stricmp(hook->classname, "hook"))
        return qfalse;
    // Prefer the authoritative parent backlink. A zero-initialized
    // otherEntityNum must not make another client's hook belong to client 0.
    if (hook->parent && hook->parent->inuse && hook->parent->client &&
        hook->parent->client->hook == hook)
        return hook->parent == self;
    if (hook->r.ownerNum >= 0 && hook->r.ownerNum < level.num_entities) {
        const gentity_t *owner = &g_entities[hook->r.ownerNum];
        if (owner->inuse && owner->client && owner->client->hook == hook)
            return owner == self;
    }
    if (hook->s.otherEntityNum >= 0 && hook->s.otherEntityNum < level.num_entities) {
        const gentity_t *owner = &g_entities[hook->s.otherEntityNum];
        if (owner->inuse && owner->client && owner->client->hook == hook)
            return owner == self;
    }
    return qfalse;
}

static qboolean BotGrappleCanStart(const gentity_t *self)
{
    if (!self || !self->client || self->health <= 0)
        return qfalse;
    const gclient_t *client = self->client;
    const playerState_t *ps = &client->ps;
    // These are the native new-shot gates in ClientThink_real. A hook that
    // is already flying/attached has a separate ownership check below.
    return m_enable_grapple.integer == 1 &&
        (ps->stats[STAT_HOLDABLE_ITEMS] & (1 << HI_GRAPPLE)) &&
        client->skillLevel[SK_GRAPPLE] >= FORCE_LEVEL_1 &&
        (ps->pm_type == PM_NORMAL || ps->pm_type == PM_JETPACK) && ps->stats[STAT_HEALTH] > 0 &&
        !ps->emplacedIndex && !ps->duelInProgress && !BG_SaberInAttack(ps->saberMove) &&
        !client->hookhasbeenfired && !client->fireHeld && !client->hook &&
        client->hookDebounceTime <= level.time;
}

static qboolean BotGrappleTraversalActive(const bot_state_t *bs)
{
    if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS)
        return qfalse;
    const gentity_t *self = &g_entities[bs->client];
    if (!self->client || self->health <= 0 || self->client->ps.pm_type != PM_NORMAL ||
        self->client->ps.stats[STAT_HEALTH] <= 0 || self->client->ps.emplacedIndex)
        return qfalse;
    if (BotGrappleHasLiveHook(self) && self->client->fireHeld)
        return qtrue;
    const int elapsed = level.time - botGrappleStartTime[bs->client];
    return botGrappleActive[bs->client] && elapsed >= 0 &&
        elapsed <= BOT_GRAPPLE_FIRE_GRACE_MS && BotGrappleCanStart(self);
}

// ONE function: decides when to press (and briefly hold) the grapple button.
// Behaviour:
//  - When we start a grapple, we record the hook point and start time.
//  - While we are far from that point and under the time cap, we keep holding BUTTON_GRAPPLE.
//  - Once we are close enough (distance^2 <= BOT_GRAPPLE_REACH_EPSILON_SQ) OR we exceed
//    BOT_GRAPPLE_MAX_HOLD_MS, we stop pressing and clear active state.

// ---------------------------------------------------------------------------
// BotSelectGrappleTarget
// Picks a grapple point by sampling several "high" aim pitches and choosing a
// useful hook (favor height + distance). Enforces >=60 degrees upward.
// Returns qtrue if a valid hook is found, and fills outPoint.
// ---------------------------------------------------------------------------
static qboolean BotSelectGrappleTarget(bot_state_t *bs, gentity_t *self, const bot_input_t *bi, float minDist, float minDz, vec3_t outPoint)
{
	int clientNum;
	vec3_t startHook;
	vec3_t routeDir;
	vec3_t baseAng;
	qboolean hasRouteDir = qfalse;
	int i;

	if (!bs || !self || !self->client)
		return qfalse;

	clientNum = bs->client;

	VectorCopy(self->client->ps.origin, startHook);
	startHook[2] += self->client->ps.viewheight;

	/* Use the bot's route as the horizontal direction so grappling still advances
	 * through the map.  The older rescue code was aiming almost straight up, which
	 * frequently attached to nearby ceilings and left bots stuck under them. */
	hasRouteDir = BotJetpackRouteDir(bs, routeDir);
	if (hasRouteDir)
	{
		vectoangles(routeDir, baseAng);
	}
	else
	{
		VectorCopy(bs->viewangles, baseAng);
	}

	{
		/* Moderate upward pitches.  Keep -60 as the steepest normal sample, but do
		 * not use -70/-80/-86 unless the selector is explicitly asked for a fatal
		 * fall rescue, and even then reject near-vertical hits below. */
		const float pitches[] = { -22.0f, -32.0f, -42.0f, -52.0f, -60.0f };
		float bestScore = -1.0f;
		float minHoriz = minDist * 0.55f;
		float maxRiseRun = (minDz >= BOT_GRAPPLE_GAP_HOOK_DZ) ? 1.95f : 1.35f;
		vec3_t best;

		if (minHoriz < 220.0f)
			minHoriz = 220.0f;
		if (minDz >= BOT_GRAPPLE_GAP_HOOK_DZ && minHoriz < 180.0f)
			minHoriz = 180.0f;

		VectorClear(best);

		for (i = 0; i < (int)(sizeof(pitches)/sizeof(pitches[0])); i++)
		{
			vec3_t ang, fwd, right, up, dir, endHook;
			trace_t tr;

			VectorCopy(baseAng, ang);
			ang[PITCH] = pitches[i];
			if (ang[PITCH] < -64.0f) ang[PITCH] = -64.0f;

			AngleVectors(ang, fwd, right, up);
			VectorCopy(fwd, dir);

			/* Only a light lift bias: enough to find high walls/forward ceilings, but
			 * not enough to turn every trace into a straight-up ceiling hook. */
			dir[2] += (minDz >= BOT_GRAPPLE_GAP_HOOK_DZ) ? 0.28f : 0.18f;

			if (VectorNormalize(dir) == 0.0f)
				continue;

			VectorMA(startHook, BOT_GRAPPLE_TRACE_RANGE, dir, endHook);
			trap_Trace(&tr, startHook, NULL, NULL, endHook, clientNum, MASK_SOLID);

			if (tr.fraction < 1.0f)
			{
				vec3_t toHit;
				float distSq;
				float horiz;
				float dz;
				float riseRun;

				VectorSubtract(tr.endpos, startHook, toHit);
				distSq = toHit[0]*toHit[0] + toHit[1]*toHit[1] + toHit[2]*toHit[2];
				horiz = sqrtf(toHit[0]*toHit[0] + toHit[1]*toHit[1]);
				dz = toHit[2];

				if (distSq < (minDist*minDist) || dz < minDz || horiz < minHoriz)
					continue;

				riseRun = dz / (horiz > 1.0f ? horiz : 1.0f);
				if (riseRun > maxRiseRun)
					continue;

				/* Avoid shooting into a very nearby low ceiling.  A ceiling hit is still
				 * valid when it is far enough forward to pull the bot through the route. */
				if (tr.plane.normal[2] < -0.55f && horiz < (minHoriz + 128.0f))
					continue;

				{
					float dist = sqrtf(distSq);
					float steepPenalty = riseRun * riseRun * 160.0f;
					float wallBonus = (tr.plane.normal[2] > -0.35f) ? 140.0f : 0.0f;
					float score = (0.60f * horiz) + (0.45f * dz) + (0.20f * dist) + wallBonus - steepPenalty;

					if (score > bestScore)
					{
						bestScore = score;
						VectorCopy(tr.endpos, best);
					}
				}
			}
		}

		if (bestScore > 0.0f)
		{
			VectorCopy(best, outPoint);
			return qtrue;
		}
	}

	return qfalse;
}


static qboolean BotSelectGrappleTargetTowardPoint(bot_state_t *bs, gentity_t *self, const vec3_t point, float minDist, float minDz, vec3_t outPoint)
{
	int clientNum;
	vec3_t startHook;
	vec3_t toPoint;
	vec3_t baseAng;
	int y, p;
	const float yawOffsets[] = { 0.0f, -32.0f, 32.0f, -64.0f, 64.0f, -96.0f, 96.0f };
	const float pitches[] = { -18.0f, -28.0f, -38.0f, -48.0f, -58.0f };
	float bestScore = -1.0f;
	float minHoriz = minDist * 0.55f;
	float maxRiseRun = (minDz >= BOT_GRAPPLE_GAP_HOOK_DZ) ? 1.95f : 1.35f;
	vec3_t best;

	if (!bs || !self || !self->client)
		return qfalse;

	clientNum = bs->client;

	VectorCopy(self->client->ps.origin, startHook);
	startHook[2] += self->client->ps.viewheight;
	VectorSubtract(point, startHook, toPoint);
	toPoint[2] = 0.0f;
	if (VectorNormalize(toPoint) == 0.0f)
		return qfalse;
	vectoangles(toPoint, baseAng);

	if (minHoriz < 220.0f)
		minHoriz = 220.0f;
	if (minDz >= BOT_GRAPPLE_GAP_HOOK_DZ && minHoriz < 180.0f)
		minHoriz = 180.0f;

	VectorClear(best);

	/* Enemy grapples must not assume the enemy is in the route/front direction.
	 * Scan a controlled horizontal fan around the enemy direction, but keep the
	 * same anti-vertical filters so bots do not hook straight into ceilings. */
	for (y = 0; y < (int)(sizeof(yawOffsets)/sizeof(yawOffsets[0])); y++)
	{
		for (p = 0; p < (int)(sizeof(pitches)/sizeof(pitches[0])); p++)
		{
			vec3_t ang, fwd, right, up, dir, endHook;
			trace_t tr;

			VectorCopy(baseAng, ang);
			ang[YAW] += yawOffsets[y];
			ang[PITCH] = pitches[p];
			if (ang[PITCH] < -64.0f) ang[PITCH] = -64.0f;

			AngleVectors(ang, fwd, right, up);
			VectorCopy(fwd, dir);
			dir[2] += (minDz >= BOT_GRAPPLE_GAP_HOOK_DZ) ? 0.25f : 0.15f;

			if (VectorNormalize(dir) == 0.0f)
				continue;

			VectorMA(startHook, BOT_GRAPPLE_TRACE_RANGE, dir, endHook);
			trap_Trace(&tr, startHook, NULL, NULL, endHook, clientNum, MASK_SOLID);

			if (tr.fraction < 1.0f)
			{
				vec3_t toHit;
				float distSq;
				float horiz;
				float dz;
				float riseRun;

				VectorSubtract(tr.endpos, startHook, toHit);
				distSq = toHit[0]*toHit[0] + toHit[1]*toHit[1] + toHit[2]*toHit[2];
				horiz = sqrtf(toHit[0]*toHit[0] + toHit[1]*toHit[1]);
				dz = toHit[2];

				if (distSq < (minDist*minDist) || dz < minDz || horiz < minHoriz)
					continue;

				riseRun = dz / (horiz > 1.0f ? horiz : 1.0f);
				if (riseRun > maxRiseRun)
					continue;

				if (tr.plane.normal[2] < -0.55f && horiz < (minHoriz + 128.0f))
					continue;

				{
					float dist = sqrtf(distSq);
					float yawPenalty = fabs(yawOffsets[y]) * 2.0f;
					float steepPenalty = riseRun * riseRun * 160.0f;
					float wallBonus = (tr.plane.normal[2] > -0.35f) ? 140.0f : 0.0f;
					float score = (0.60f * horiz) + (0.45f * dz) + (0.20f * dist) + wallBonus - steepPenalty - yawPenalty;

					if (score > bestScore)
					{
						bestScore = score;
						VectorCopy(tr.endpos, best);
					}
				}
			}
		}
	}

	if (bestScore > 0.0f)
	{
		VectorCopy(best, outPoint);
		return qtrue;
	}

	return qfalse;
}


static void BotAimAtPoint(bot_state_t *bs, bot_input_t *bi, gentity_t *self, const vec3_t point)
{
	vec3_t start, dir, ang;

	if (!bs || !bi || !self || !self->client)
		return;

	VectorCopy(self->client->ps.origin, start);
	start[2] += self->client->ps.viewheight;
	VectorSubtract(point, start, dir);
	if (VectorNormalize(dir) == 0.0f)
		return;

	vectoangles(dir, ang);
	if (ang[PITCH] > 180.0f)
		ang[PITCH] -= 360.0f;
	ang[ROLL] = 0.0f;

	VectorCopy(ang, bs->ideal_viewangles);
	VectorCopy(ang, bs->viewangles);
	VectorCopy(ang, bi->viewangles);
}

int PassStandardEnemyChecks(bot_state_t *bs, gentity_t *en);

static qboolean BotGrappleTraceShootTarget(gentity_t *self, gentity_t *enemy, vec3_t target)
{
	vec3_t start;
	trace_t tr;

	if (!self || !self->client || !enemy || !enemy->inuse || !enemy->client || enemy->health <= 0)
		return qfalse;

	VectorCopy(self->client->ps.origin, start);
	start[2] += self->client->ps.viewheight;

	VectorCopy(enemy->client->ps.origin, target);
	target[2] += enemy->client->ps.viewheight;

	trap_Trace(&tr, start, NULL, NULL, target, self->s.number, MASK_SHOT);
	if (tr.fraction < 1.0f && tr.entityNum != enemy->s.number)
		return qfalse;

	return qtrue;
}

static gentity_t *BotFindGrappleCombatTarget(bot_state_t *bs, gentity_t *self, vec3_t target)
{
	gentity_t *best = NULL;
	float bestScore = -999999.0f;
	int i;

	if (!bs || !self || !self->client)
		return NULL;

	/* While grappled the bot may be facing the hook, so bs->frame_Enemy_Vis/FOV
	 * can be false even when a valid enemy is plainly visible beside or behind it.
	 * Keep the current enemy if it is shootable from any direction, otherwise do a
	 * small 360-degree LOS scan and let combat aim turn to that target. */
	if (bs->currentEnemy &&
		PassStandardEnemyChecks(bs, bs->currentEnemy) &&
		BotGrappleTraceShootTarget(self, bs->currentEnemy, target))
	{
		return bs->currentEnemy;
	}

	for (i = 0; i < level.num_entities; i++)
	{
		gentity_t *ent;
		vec3_t tmpTarget;
		float distSq;
		float score;

		if (i == self->s.number)
			continue;

		ent = &g_entities[i];
		if (!ent->inuse || !ent->client || ent->health <= 0)
			continue;

		if (!PassStandardEnemyChecks(bs, ent))
			continue;

		/* PassLovedOneCheck assumes player/client style targets.  Use it for real
		 * clients, but keep NPC/vehicle targets available to the 360 scan. */
		if (i < MAX_CLIENTS && !PassLovedOneCheck(bs, ent))
			continue;

		if (!BotGrappleTraceShootTarget(self, ent, tmpTarget))
			continue;

		distSq = DistanceSquared(self->client->ps.origin, ent->client->ps.origin);
		score = 1000000.0f - distSq;
		if (ent->client->ps.eFlags & (EF_FIRING | EF_ALT_FIRING))
			score += 200000.0f;
		if (ent->client->ps.powerups[PW_REDFLAG] || ent->client->ps.powerups[PW_BLUEFLAG])
			score += 250000.0f;
		if (bs->lastHurt && bs->lastHurt->s.number == i)
			score += 150000.0f;
		if (bs->revengeEnemy && bs->revengeEnemy->s.number == i)
			score += 125000.0f;

		if (score > bestScore)
		{
			bestScore = score;
			best = ent;
			VectorCopy(tmpTarget, target);
		}
	}

	return best;
}

static qboolean BotGrappleAimAndFightEnemy(bot_state_t *bs, bot_input_t *bi, gentity_t *self)
{
	gentity_t *enemy;
	vec3_t start, target, dir, ang;

	if (!bs || !bi || !self || !self->client)
		return qfalse;

	enemy = BotFindGrappleCombatTarget(bs, self, target);
	if (!enemy)
		return qfalse;

	VectorCopy(self->client->ps.origin, start);
	start[2] += self->client->ps.viewheight;

	VectorSubtract(target, start, dir);
	if (VectorNormalize(dir) == 0.0f)
		return qfalse;

	vectoangles(dir, ang);
	if (ang[PITCH] > 180.0f)
		ang[PITCH] -= 360.0f;
	ang[ROLL] = 0.0f;

	VectorCopy(ang, bs->ideal_viewangles);
	VectorCopy(ang, bs->viewangles);
	VectorCopy(ang, bi->viewangles);

	if (bs->cur_ps.weapon != WP_NONE && bs->cur_ps.weapon != WP_SABER && bs->cur_ps.weapon != WP_MELEE)
	{
		bi->actionflags |= ACTION_ATTACK;
	}

	return qtrue;
}

static void BotStopGrappleAI(int clientNum)
{
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
		return;

	botGrappleActive[clientNum] = qfalse;
	botGrapplePassiveSince[clientNum] = 0;
}

static void BotCommitToActiveGrapple(bot_state_t *bs, bot_input_t *bi, gentity_t *self, const vec3_t toHook)
{
	if (!bs || !bi || !self || !self->client)
		return;

	/* A visible grapple should not leave normal route-walking active underneath it,
	 * but do not turn every attached hook into constant vertical jumping.  Move
	 * into the pull and jump only when the hook is clearly forward-and-above. */
	bi->actionflags &= ~(ACTION_MOVEBACK | ACTION_MOVELEFT | ACTION_MOVERIGHT | ACTION_WALK);
	bi->actionflags |= ACTION_GRAPPLE | ACTION_MOVEFORWARD;

	{
		float horiz = sqrtf(toHook[0]*toHook[0] + toHook[1]*toHook[1]);
		if (self->client->ps.groundEntityNum != ENTITYNUM_NONE && toHook[2] > 96.0f && horiz > 160.0f)
		{
			bi->actionflags |= ACTION_JUMP;
		}
	}
}

static void BotStartGrapple(bot_state_t *bs, gentity_t *self, bot_input_t *bi,
	const vec3_t hook, int decisionDelay, int useCooldown, int retryDelay)
{
	int clientNum;

	if (!bs || !self || !self->client || !bi)
		return;

	clientNum = bs->client;
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
		return;

	VectorCopy(hook, botGrapplePoint[clientNum]);
	botGrappleActive[clientNum] = qtrue;
	botGrapplePassiveSince[clientNum] = 0;
	botGrappleStartTime[clientNum] = level.time;
	botNextGrappleDecision[clientNum] = level.time + decisionDelay;
	botGrappleUseCooldownUntil[clientNum] = level.time + useCooldown;
	if (retryDelay > 0)
		botGrappleRetryUntil[clientNum] = level.time + retryDelay;

	/* The server fires the hook along ps.viewangles.  Picked trace targets are
	 * useless unless the bot is forced to look at the chosen wall/ceiling point
	 * on the same command that presses BUTTON_GRAPPLE. */
	BotAimAtPoint(bs, bi, self, hook);
	bi->actionflags |= ACTION_GRAPPLE;
}


// A proved Force arc depends on preserving its hold/release history. Native
// PM_CheckJump clears Levitation/start height when GRAPPLE is pressed, even
// before a hook attaches. Finish that bounded arc before starting a new hook;
// existing hooks and uncommitted falling rescues keep their normal controller.
static qboolean BotForceJumpArcCommitted(const bot_state_t *bs)
{
    const playerState_t *ps = &g_entities[bs->client].client->ps;
    return ps->pm_type == PM_NORMAL && ps->groundEntityNum == ENTITYNUM_NONE &&
        botCliffJumpUntil[bs->client] > ps->commandTime &&
        botCliffJumpHoldUntil[bs->client] > 0;
}

void BotHandleGrapple(bot_state_t* bs, bot_input_t* bi, const vec3_t fwd)
{
	int        clientNum;
	gentity_t* self;
	int        now;
	qboolean   wantGrapple = qfalse;
	qboolean   haveHookPoint = qfalse;
	trace_t    trHook;  // last hook trace we want to use

	if (!bs || !bi)
		return;

	clientNum = bs->client;
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
		return;

	self = &g_entities[clientNum];
	if (!self || !self->client)
		return;

    if (!BotGrappleHasLiveHook(self) && BotForceJumpArcCommitted(bs)) {
        // Clear an EA request as well as avoiding a new local decision. Do not
        // consume a hook cooldown for an action the current arc cannot use.
        bi->actionflags &= ~ACTION_GRAPPLE;
        BotStopGrappleAI(clientNum);
        return;
    }

	if (self->health <= 0 || self->client->ps.pm_type == PM_DEAD ||
        self->client->ps.emplacedIndex ||
        (!BotGrappleHasLiveHook(self) && !BotGrappleCanStart(self)) ||
        (botGrappleActive[clientNum] && botGrappleStartTime[clientNum] > level.time))
	{
		BotStopGrappleAI(clientNum);
		return;
	}

	now = level.time;

	const qboolean airborne = (bs->cur_ps.groundEntityNum == ENTITYNUM_NONE) ? qtrue : qfalse;

	// -------------------------------------------------
	// Expanded grapple usage cases:
	//  - Long waypoint travel (prefer far/high hooks).
	//  - Enemy far above (contest high ground).
	//  - Over void/high drop (avoid falling by grabbing a hook).
	// -------------------------------------------------
	if (!botGrappleActive[clientNum] && BotHasGrapple(bs) && now > botGrappleUseCooldownUntil[clientNum] && now > botGrappleRetryUntil[clientNum])
	{
		vec3_t hook;


		// Waypoint stall recovery: if our goal waypoint is above us and we're not progressing,
		// try to grapple up even if overall path isn't long.
		if (bs->wpCurrent && BotWaypointProgressStalled(bs))
		{
			float dzWP = bs->wpCurrent->origin[2] - bs->origin[2];
			if (dzWP > 96.0f && bs->frame_Waypoint_Len < 900.0f)
			{
				if (BotSelectGrappleTarget(bs, self, bi, 420.0f, 220.0f, hook))
				{
					BotStartGrapple(bs, self, bi, hook, BOT_GRAPPLE_DECIDE_INTERVAL, BOT_GRAPPLE_USE_COOLDOWN, 250);
					return;
				}
			}
		}

		if (bs->frame_Waypoint_Len > 360.0f)
		{
			if (BotSelectGrappleTarget(bs, self, bi, 420.0f, BOT_GRAPPLE_MIN_HOOK_DZ, hook))
			{
				BotStartGrapple(bs, self, bi, hook, BOT_GRAPPLE_DECIDE_INTERVAL, BOT_GRAPPLE_USE_COOLDOWN, 0);
				return;
			}
		}

		if (bs->currentEnemy && bs->currentEnemy->client && bs->currentEnemy->health > 0)
		{
			float dzGoal = bs->currentEnemy->r.currentOrigin[2] - bs->origin[2];
			if (dzGoal > 220.0f)
			{
				/* Enemy can be anywhere around the bot.  For enemy-driven grapple
				 * starts, search around the enemy direction first; fall back to the
				 * route-aware selector if no useful side wall/ceiling is found. */
				if (BotSelectGrappleTargetTowardPoint(bs, self, bs->currentEnemy->r.currentOrigin, 420.0f, 220.0f, hook) ||
					BotSelectGrappleTarget(bs, self, bi, 420.0f, 220.0f, hook))
				{
					BotStartGrapple(bs, self, bi, hook, BOT_GRAPPLE_DECIDE_INTERVAL, BOT_GRAPPLE_USE_COOLDOWN, 0);
					return;
				}
			}
		}

		if (bs->cur_ps.groundEntityNum == ENTITYNUM_NONE && bs->cur_ps.velocity[2] < -180.0f)
		{
			if (BotSelectGrappleTarget(bs, self, bi, 420.0f, 220.0f, hook))
			{
				BotStartGrapple(bs, self, bi, hook, 100, 1200, 250);
				return;
			}
		}
	}


	// Do not start a new grapple too frequently (cooldown between uses).
	if (!airborne && !botGrappleActive[clientNum] && botGrappleUseCooldownUntil[clientNum] > now)
	{
		return;
	}

	// ---------------------------------------------------------
	// 0) Already mid-grapple? Hold until we reach the hook OR
	//    we've been holding long enough, then release.
	// ---------------------------------------------------------
	if (botGrappleActive[clientNum])
	{
		int   elapsed = now - botGrappleStartTime[clientNum];
		vec3_t toHook;
		float  distSq;


		// If we're very high above ground, try to rehook instead of releasing into a lethal fall.
		{
			trace_t trDown;
			vec3_t startG, endG;
			float groundDist = BOT_DROP_TRACE_DEPTH;

			VectorCopy(self->client->ps.origin, startG);
			VectorCopy(startG, endG);
			endG[2] -= BOT_DROP_TRACE_DEPTH;
			trap_Trace(&trDown, startG, self->r.mins, self->r.maxs, endG, clientNum, MASK_PLAYERSOLID);
			if (trDown.fraction < 1.0f)
				groundDist = startG[2] - trDown.endpos[2];

			if (groundDist > (BOT_FATAL_DROP + 160.0f) && (airborne || now > botGrappleUseCooldownUntil[clientNum]))
			{
				vec3_t hook;

				/* While crossing a lethal gap, do not rehook to a flat/low point.
				 * Use the bot route for horizontal direction, but require a high hook
				 * so the pull has enough upward component to prevent a fatal fall. */
				if (BotSelectGrappleTarget(bs, self, bi, 420.0f, BOT_GRAPPLE_GAP_HOOK_DZ, hook))
				{
					BotStartGrapple(bs, self, bi, hook, 50, 900, 250);
					return;
				}
			}
		}

		// Hard safety cap: never hold longer than BOT_GRAPPLE_MAX_HOLD_MS
		if (elapsed > BOT_GRAPPLE_MAX_HOLD_MS)
		{
			BotStopGrappleAI(clientNum);
			return; // stop pressing; g_active will free the hook
		}

		VectorSubtract(botGrapplePoint[clientNum], bs->origin, toHook);
		distSq = toHook[0] * toHook[0] + toHook[1] * toHook[1] + toHook[2] * toHook[2];

		/* Keep the AI grapple state synced to the real server hook.  A bot may
		 * decide to grapple while weaponTime/debounce prevents the shot, or the
		 * hook missile may miss/never attach.  In both cases, do not leave a
		 * visible/passive tether around for the full hold time. */
		if (!self->client->hook)
		{
			if (elapsed > BOT_GRAPPLE_FIRE_GRACE_MS)
			{
				BotStopGrappleAI(clientNum);
				return;
			}

			BotAimAtPoint(bs, bi, self, botGrapplePoint[clientNum]);
			bi->actionflags |= ACTION_GRAPPLE;
			return;
		}

		if (!(self->client->ps.pm_flags & PMF_GRAPPLE_PULL))
		{
			if (elapsed > BOT_GRAPPLE_ATTACH_GRACE_MS)
			{
				BotStopGrappleAI(clientNum);
				return;
			}

			BotAimAtPoint(bs, bi, self, botGrapplePoint[clientNum]);
			bi->actionflags |= ACTION_GRAPPLE;
			return;
		}

		/* Real hook is attached.  Keep the grapple button and pull movement committed,
		 * but do not force the bot to stare at the hook if it has a visible enemy.
		 * Once attached, the server pull does not require viewangles to remain on the
		 * hook point, so combat aim/fire can work like before. */
		BotCommitToActiveGrapple(bs, bi, self, toHook);
		if (!BotGrappleAimAndFightEnemy(bs, bi, self))
		{
			BotAimAtPoint(bs, bi, self, botGrapplePoint[clientNum]);
		}

		/* Allow the hook to remain for a short window, but if a high/ceiling hook
		 * is not lifting the bot at all, release it and let the normal cooldown
		 * advance the route instead of dragging a useless visible line around. */
		if (toHook[2] > 96.0f && self->client->ps.groundEntityNum != ENTITYNUM_NONE &&
			self->client->ps.velocity[2] < BOT_GRAPPLE_MIN_UPVEL)
		{
			if (!botGrapplePassiveSince[clientNum])
			{
				botGrapplePassiveSince[clientNum] = now;
			}
			else if (now - botGrapplePassiveSince[clientNum] > BOT_GRAPPLE_PASSIVE_GRACE_MS)
			{
				BotStopGrappleAI(clientNum);
				return;
			}
		}
		else
		{
			botGrapplePassiveSince[clientNum] = 0;
		}

		// Movement says "reached hook when distance == 0".
		// We treat anything <= eps^2 as 0.
		if (distSq > BOT_GRAPPLE_REACH_EPSILON_SQ)
		{
			return;
		}

		// Reached the hook (distance ~ 0) -> stop forcing grapple immediately
		BotStopGrappleAI(clientNum);
		return;
	}

	// Only decide to start a new grapple every so often
	if (botNextGrappleDecision[clientNum] > now)
		return;

	// -------------------------------------------------
	// Fall rescue grapple:
	// If we're airborne and falling fast, try to grab a high surface ahead/up to save ourselves.
	// (Works well for elevator shafts / holes, and gives "Spider-Man" recovery.)
	// -------------------------------------------------
	if (BotHasGrapple(bs) &&
		bs->cur_ps.groundEntityNum == ENTITYNUM_NONE &&
		bs->cur_ps.velocity[2] < -280.0f &&
		now > botGrappleRetryUntil[clientNum] &&
		now > botGrappleUseCooldownUntil[clientNum])
	{
		vec3_t hook;

		/* Emergency falling rescue: follow the route horizontally if possible,
		 * but require a high hook so the grapple actually lifts the bot instead
		 * of pulling it flat across a fatal gap. */
		if (BotSelectGrappleTarget(bs, self, bi, 420.0f, BOT_GRAPPLE_GAP_HOOK_DZ, hook))
		{
			BotStartGrapple(bs, self, bi, hook, 100, 1200, 250);
			return;
		}

		botGrappleRetryUntil[clientNum] = now + 250;
	}


	// ---------------------------------------
	// A) Dangerous drop / shaft ahead
	// ---------------------------------------
	{
		vec3_t  checkOrigin, start, endDown;
		trace_t trDrop;
		float   dropHeight;

		VectorMA(bs->origin, BOT_DROP_CHECK_DIST, fwd, checkOrigin);
		VectorCopy(checkOrigin, start);
		start[2] += 16.0f;
		VectorCopy(start, endDown);
		endDown[2] -= BOT_DROP_TRACE_DEPTH;

		trap_Trace(&trDrop, start, self->r.mins, self->r.maxs, endDown, clientNum, MASK_PLAYERSOLID);

		if (trDrop.fraction == 1.0f)
		{
			dropHeight = BOT_MAX_SAFE_DROP + 999.0f; // open shaft
		}
		else
		{
			dropHeight = start[2] - trDrop.endpos[2];
		}

if (dropHeight > BOT_MAX_SAFE_DROP + 16.0f)
{
    vec3_t hook;
    float requiredDz = (dropHeight > BOT_FATAL_DROP) ? BOT_GRAPPLE_GAP_HOOK_DZ : BOT_GRAPPLE_MIN_HOOK_DZ;

    /* When the route crosses a deep/fatal gap, a low grapple point is a trap:
     * it pulls mostly sideways and the bot still drops.  Reuse the route-aware
     * selector, but require a much higher hook for fatal gaps. */
    if (BotSelectGrappleTarget(bs, self, bi, 360.0f, requiredDz, hook))
    {
        VectorCopy(hook, trHook.endpos);
        wantGrapple   = qtrue;
        haveHookPoint = qtrue;
    }
}


	}

	// ---------------------------------------
	// B) High & far enemy: climb/swing to them
	// ---------------------------------------
	if (!wantGrapple &&
		bs->currentEnemy && bs->currentEnemy->client && bs->currentEnemy->health > 0)
	{
		float dist = Distance(bs->origin, bs->currentEnemy->r.currentOrigin);
		float dz   = bs->currentEnemy->r.currentOrigin[2] - bs->origin[2];

		if (dist >= BOT_GRAPPLE_MIN_DIST && dist <= BOT_GRAPPLE_MAX_DIST && dz >= BOT_GRAPPLE_MIN_DZ)
		{
			vec3_t hook;
			if (BotSelectGrappleTargetTowardPoint(bs, self, bs->currentEnemy->r.currentOrigin, 420.0f, BOT_GRAPPLE_MIN_HOOK_DZ, hook) ||
				BotSelectGrappleTarget(bs, self, bi, 420.0f, BOT_GRAPPLE_MIN_HOOK_DZ, hook))
			{
				VectorCopy(hook, trHook.endpos);
				wantGrapple   = qtrue;
				haveHookPoint = qtrue;
			}
		}
	}

	// ---------------------------------------
	// C) General climbing / movement in open space
	// ---------------------------------------
	if (!wantGrapple)
	{
		vec3_t horizVel;
		float  speed;

		VectorCopy(bs->cur_ps.velocity, horizVel);
		horizVel[2] = 0.0f;
		speed = VectorLength(horizVel);

		if (speed > 120.0f && Q_irand(0, 1000) < 25) // opportunistic travel grapples
		{
			vec3_t hook;
			if (BotSelectGrappleTarget(bs, self, bi, 420.0f, BOT_GRAPPLE_MIN_HOOK_DZ, hook))
			{
				VectorCopy(hook, trHook.endpos);
				wantGrapple   = qtrue;
				haveHookPoint = qtrue;
			}
		}
	}


	if (!wantGrapple || !haveHookPoint)
		return;

	// -------------------------------------------------
	// Start a new grapple:
	//  - record hook point & start time
	//  - mark active
	//  - set decision + use cooldown
	//  - press grapple this frame
	// -------------------------------------------------
	BotStartGrapple(bs, self, bi, trHook.endpos, BOT_GRAPPLE_DECIDE_INTERVAL, BOT_GRAPPLE_USE_COOLDOWN, 0);
}


// ---------------------------------------------------------------------------
// BotHandleCliffSafety
// Prevent unsupported route, combat and recovery movement. The check runs on
// the finished usercmd, after every movement overlay and boarding wait.
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// BotApplyMoveCommit
// Reduce forward/back/side thrashing by committing to a chosen move for a
// short window when not in combat and not in special states.
// ---------------------------------------------------------------------------
static void BotApplyMoveCommit(bot_state_t *bs, bot_input_t *bi)
{
	int clientNum, now;
	int mvFlags;

	if (!bs || !bi)
		return;

	clientNum = bs->client;
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
		return;

	now = level.time;

	// Don't interfere with combat or ledge/wall states.
	if (bs->currentEnemy)
		return;
	if (bs->cur_ps.pm_flags & PMF_STUCK_TO_WALL)
		return;

	mvFlags = bi->actionflags & (ACTION_MOVEFORWARD | ACTION_MOVEBACK | ACTION_MOVELEFT | ACTION_MOVERIGHT);

	if (botMoveCommitUntil[clientNum] > now && botMoveCommitFlags[clientNum])
	{
		bi->actionflags &= ~(ACTION_MOVEFORWARD | ACTION_MOVEBACK | ACTION_MOVELEFT | ACTION_MOVERIGHT);
		bi->actionflags |= botMoveCommitFlags[clientNum];
		return;
	}

	if (mvFlags)
	{
		botMoveCommitFlags[clientNum] = mvFlags;
		botMoveCommitUntil[clientNum] = now + 220;
	}
	else
	{
		botMoveCommitFlags[clientNum] = 0;
	}
}

// ---------------------------------------------------------------------------
// BotUnderLiftTrace
// More reliable "under mover" detection using an upward trace for ET_MOVER.
// ---------------------------------------------------------------------------
static qboolean BotUnderLiftTrace(bot_state_t *bs)
{
	int clientNum;
	gentity_t *self;
	trace_t tr;
	vec3_t start, end;

	if (!bs)
		return qfalse;

	clientNum = bs->client;
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
		return qfalse;

	self = &g_entities[clientNum];
	if (!self || !self->client)
		return qfalse;

	VectorCopy(bs->origin, start);
	start[2] += 8.0f;
	VectorCopy(start, end);
	end[2] += 160.0f;

	trap_Trace(&tr, start, self->r.mins, self->r.maxs, end, clientNum, MASK_PLAYERSOLID);

	if (tr.fraction < 1.0f && tr.entityNum >= 0 && tr.entityNum < ENTITYNUM_MAX_NORMAL)
	{
		gentity_t *hit = &g_entities[tr.entityNum];
		if (hit && hit->s.eType == ET_MOVER)
		{
			// If our head-space is close to the mover's underside, assume we're under it.
			if (start[2] < hit->r.absmin[2] + 32.0f)
				return qtrue;
		}
	}

	return qfalse;
}

// The final usercmd is the only authoritative horizontal intent: botlib's
// world-space direction and ACTION_MOVE flags have already been combined and
// clamped. Checking either input separately misses route movement or leaves a
// forward vector cancelling a nominal back-away command.
static float BotCliffCommandDirection(const usercmd_t *cmd, const vec3_t forward,
	const vec3_t right, vec3_t direction)
{
	for (int i = 0; i < 3; ++i)
		direction[i] = forward[i] * cmd->forwardmove + right[i] * cmd->rightmove;
	direction[2] = 0.0f;
	return VectorNormalize(direction);
}

static void BotCliffSetMove(usercmd_t *cmd, const vec3_t direction,
	const vec3_t forward, const vec3_t right, int cap)
{
	const float f = DotProduct(direction, forward), r = DotProduct(direction, right);
	const float peak = fmaxf(fabsf(f), fabsf(r));
	cmd->forwardmove = peak > 0.0f ? ClampChar((int)roundf(f * cap / peak)) : 0;
	cmd->rightmove = peak > 0.0f ? ClampChar((int)roundf(r * cap / peak)) : 0;
}

static qboolean BotCliffHasJumpRoute(const bot_state_t *bs)
{
	return bs->wpCurrent &&
		((bs->wpCurrent->flags & WPFLAG_JUMP) || bs->wpCurrent->forceJumpTo ||
		bs->forceJumping > level.time);
}

static float BotCliffCommandSeconds(const gentity_t *self, const usercmd_t *cmd)
{
	int commandMsec = cmd->serverTime - self->client->ps.commandTime;
	if (pmove_fixed.integer || self->client->pers.pmoveFixed)
		commandMsec += fminf(33.0f, fmaxf(8.0f, pmove_msec.integer)) - 1;
	return fminf(1.0f, fmaxf(0.001f, commandMsec * 0.001f));
}

static qboolean BotCliffLandingSafe(gentity_t *self, const trace_t *contact,
	const vec3_t direction, const vec3_t velocity, float wishSpeed, float commandSeconds, int mask)
{
	const playerState_t *ps = &self->client->ps;
	if (contact->plane.normal[2] < 0.7f ||
		ps->origin[2] - contact->endpos[2] > BOT_MAX_SAFE_DROP ||
		(contact->contents & (CONTENTS_BOTCLIP | CONTENTS_LAVA | CONTENTS_SLIME)) ||
		(contact->entityNum != ENTITYNUM_WORLD && (contact->entityNum < 0 ||
		contact->entityNum >= ENTITYNUM_WORLD || g_entities[contact->entityNum].client)))
		return qfalse;
	// Pmove first lands when the front of the hull reaches the bank. Verify
	// a full-hull walk onto that bank and central support instead of rejecting
	// a valid first corner contact or accepting an isolated wall/actor.
	vec3_t inside, foot, below;
	const vec3_t mins = {-2, -2, 0}, maxs = {2, 2, 0};
	const float inward = fabsf(direction[0]) * fmaxf(-self->r.mins[0], self->r.maxs[0]) +
		fabsf(direction[1]) * fmaxf(-self->r.mins[1], self->r.maxs[1]) + 3.0f;
	VectorMA(contact->endpos, inward, direction, inside);
	trace_t tr;
	G_TraceWalkableSlope(self, contact->endpos, inside, mask, &tr);
	if (tr.startsolid || tr.allsolid || tr.fraction < 1.0f)
		return qfalse;
	VectorCopy(tr.endpos, foot);
	foot[2] += self->r.mins[2] + 1.0f;
	if (trap_PointContents(foot, self->s.number) & (CONTENTS_LAVA | CONTENTS_SLIME))
		return qfalse;
	VectorCopy(foot, below);
	below[2] -= STEPSIZE + 2.0f;
	trap_Trace(&tr, foot, mins, maxs, below, self->s.number,
		(mask | CONTENTS_LAVA | CONTENTS_SLIME) & ~(CONTENTS_BODY | CONTENTS_CORPSE));
	if (tr.startsolid || tr.allsolid || tr.fraction >= 1.0f ||
		tr.plane.normal[2] < 0.7f ||
		(tr.contents & (CONTENTS_BOTCLIP | CONTENTS_LAVA | CONTENTS_SLIME)) ||
		(tr.entityNum != ENTITYNUM_WORLD && (tr.entityNum < 0 ||
		tr.entityNum >= ENTITYNUM_WORLD || g_entities[tr.entityNum].client)))
		return qfalse;
	// A late command keeps running after touchdown in the same Pmove call.
	// Verify its landing runway and braking room, not only the first contact.
	// Otherwise a perfectly valid hop can land and leave a nearby edge before
	// the next bot update gets a chance to issue a ground brake.
	vec3_t drift = {velocity[0], velocity[1], 0};
	const float speed = VectorNormalize(drift);
	const float runway = fmaxf(24.0f,
		fmaxf(speed, wishSpeed) * commandSeconds + fmaxf(speed, wishSpeed) / 6.0f + 12.0f);
	if (runway > 192.0f || !G_CheckGroundPathAt(self, inside, direction, runway, BOT_MAX_SAFE_DROP))
		return qfalse;
	return speed < 1.0f || DotProduct(direction, drift) > 0.999f ||
		G_CheckGroundPathAt(self, inside, drift, runway, BOT_MAX_SAFE_DROP);
}

static qboolean BotCliffCanForceJump(const bot_state_t *bs, const usercmd_t *cmd)
{
	playerState_t *ps = &g_entities[bs->client].client->ps;
	const int jumpLevel = ps->fd.forcePowerLevel[FP_LEVITATION];
	return !(cmd->buttons & BUTTON_GRAPPLE) && BotHasForceJump(bs) &&
        jumpLevel > FORCE_LEVEL_0 && jumpLevel < NUM_FORCE_POWER_LEVELS &&
		(!ps->fd.forceJumpCharge || (ps->fd.forcePowersActive & (1 << FP_LEVITATION))) &&
		!BG_HasYsalamiri(g_gametype.integer, ps) &&
		BG_CanUseFPNow(g_gametype.integer, ps, cmd->serverTime, FP_LEVITATION) &&
		!BG_InSpecialJump(ps->legsAnim) && !BG_SaberInSpecial(ps->saberMove) &&
		!BG_SaberInSpecialAttack(ps->legsAnim);
}

// Follow the held Force-jump rules used by PM_CheckJump, including its initial
// lift, weapon-weight ceiling and release time. This is a geometry query only:
// no Force is granted, spent or activated here. It runs only for a requested
// takeoff, with at most 64 swept-hull traces over 6.4 seconds.
static qboolean BotCliffForceJumpLanding(bot_state_t *bs, const usercmd_t *cmd,
	const vec3_t direction, float wishSpeed, float *flightTime)
{
	gentity_t *self = &g_entities[bs->client];
	playerState_t *ps = &self->client->ps;
	const int jumpLevel = ps->fd.forcePowerLevel[FP_LEVITATION];
	if (!BotCliffCanForceJump(bs, cmd))
		return qfalse;
	const int weightedWeapons[] = {WP_STUN_BATON, WP_BRYAR_PISTOL, WP_BLASTER,
		WP_DISRUPTOR, WP_BOWCASTER, WP_REPEATER, WP_DEMP2, WP_FLECHETTE,
		WP_ROCKET_LAUNCHER, WP_THERMAL, WP_TRIP_MINE, WP_DET_PACK,
		WP_CONCUSSION, WP_BRYAR_OLD};
	int weaponCount = 0;
	for (int i = 0; i < (int)(sizeof(weightedWeapons) / sizeof(weightedWeapons[0])); ++i)
		if (ps->stats[STAT_WEAPONS] & (1 << weightedWeapons[i])) ++weaponCount;
	int deduction = 0;
	for (int i = 0; i < weaponCount; ++i)
		deduction += forceJumpHeight[jumpLevel] / 10;
	if (weaponCount && BG_InBackFlip(ps->legsAnim)) deduction = 200;
	const float maximumHeight = forceJumpHeight[jumpLevel] - deduction;
	int holdUntil = cmd->serverTime;
	if (bs->jumpHoldTime > holdUntil) holdUntil = bs->jumpHoldTime;
	if (bs->jumpTime > holdUntil) holdUntil = bs->jumpTime;
	const float holdSeconds = fminf(6.4f, fmaxf(0.0f, (holdUntil - ps->commandTime) * 0.001f));
	vec3_t position, velocity, from, hullMaxs;
	VectorCopy(ps->origin, position);
	VectorCopy(ps->velocity, velocity);
	velocity[2] = JUMP_VELOCITY;
	VectorCopy(position, from);
	VectorCopy(self->r.maxs, hullMaxs);
	// Cover the small arc bulge between the 100ms collision samples.
	hullMaxs[2] += fmaxf(2.0f, ps->gravity * 0.00125f);
	float time = 0.0f, power = ps->fd.forcePower;
	float drainAt = fmaxf(0.0f, (ps->fd.forcePowerDebounce[FP_LEVITATION] - ps->commandTime) * 0.001f);
	const int mask = self->clipmask | MASK_PLAYERSOLID | CONTENTS_BOTCLIP;
	for (int segment = 0; segment < 64; ++segment) {
		for (int sample = 0; sample < 4; ++sample) {
			const float step = 0.025f;
			const float height = position[2] - ps->origin[2];
			if (time < holdSeconds && velocity[2] > 0.0f) {
				if (height < maximumHeight && (height <= forceJumpHeight[0] || power > 0.0f)) {
					velocity[2] = (forceJumpHeight[jumpLevel] - height) /
						forceJumpHeight[jumpLevel] * forceJumpStrength[jumpLevel] / 10.0f +
						JUMP_VELOCITY + 150.0f;
					if (height > forceJumpHeight[0] && time >= drainAt) {
						power -= 1.0f;
						drainAt = time + (jumpLevel >= FORCE_LEVEL_2 ? 0.3f : 0.2f);
					}
				} else if (velocity[2] > JUMP_VELOCITY) {
					velocity[2] = JUMP_VELOCITY;
				}
			}
			const float add = fmaxf(0.0f, wishSpeed - DotProduct(velocity, direction));
			VectorMA(velocity, fminf(add, wishSpeed * step), direction, velocity);
			VectorMA(position, step, velocity, position);
			position[2] -= 0.5f * ps->gravity * step * step;
			velocity[2] -= ps->gravity * step;
			time += step;
		}
		trace_t tr;
		trap_Trace(&tr, from, self->r.mins, hullMaxs, position, self->s.number, mask);
		if (tr.startsolid || tr.allsolid)
			return qfalse;
		if (tr.fraction < 1.0f) {
			if (velocity[2] >= 0.0f || !BotCliffLandingSafe(self, &tr, direction,
				velocity, wishSpeed, BotCliffCommandSeconds(self, cmd), mask))
				return qfalse;
			*flightTime = time;
			return qtrue;
		}
		if (position[2] < ps->origin[2] - BOT_MAX_SAFE_DROP)
			return qfalse;
		VectorCopy(position, from);
	}
	return qfalse;
}

// A route marker alone is not permission to walk off a destroyed bridge.
// A real jump input must also have a collision-checked, supported landing.
static qboolean BotCliffHasSafeJump(bot_state_t *bs, const usercmd_t *cmd,
	const vec3_t direction, float wishSpeed, float *flightTime)
{
	gentity_t *self = &g_entities[bs->client];
	const playerState_t *ps = &self->client->ps;
	if (cmd->upmove < 10 || (ps->pm_flags & PMF_JUMP_HELD) ||
		ps->gravity <= 0 || wishSpeed < 1.0f ||
		(ps->fd.forcePowerLevel[FP_LEVITATION] > 0 && ps->fd.forcePower < FATIGUE_JUMP))
		return qfalse;
	vec3_t route, velocity, from, to;
	if (BotCliffHasJumpRoute(bs)) {
		VectorSubtract(bs->wpCurrent->origin, ps->origin, route);
		route[2] = 0.0f;
		if (VectorNormalize(route) < 1.0f || DotProduct(route, direction) < 0.8f)
			return qfalse;
	}
	if (BotCliffCanForceJump(bs, cmd))
		return BotCliffForceJumpLanding(bs, cmd, direction, wishSpeed, flightTime);
	VectorCopy(ps->velocity, velocity);
	velocity[2] = JUMP_VELOCITY;
	const float along = DotProduct(velocity, direction);
	// Ordinary PM_AirMove accelerates at 1 * wishspeed. Starting a jump
	// does not instantly give a stationary bot full running speed.
	const float addSpeed = fmaxf(0.0f, wishSpeed - along);
	const float accelerateTime = addSpeed / wishSpeed;
	VectorCopy(ps->origin, from);
	const int mask = self->clipmask | MASK_PLAYERSOLID | CONTENTS_BOTCLIP;
	const float duration = fminf(2.0f, 2.0f * JUMP_VELOCITY / ps->gravity + 0.25f);
	for (int i = 1; i <= 16; ++i) {
		const float t = duration * i / 16.0f;
		VectorMA(ps->origin, t, velocity, to);
		const float accelerating = fminf(t, accelerateTime);
		const float advance = 0.5f * wishSpeed * accelerating * accelerating +
			addSpeed * fmaxf(0.0f, t - accelerateTime);
		VectorMA(to, advance, direction, to);
		to[2] -= 0.5f * ps->gravity * t * t;
		trace_t tr;
		trap_Trace(&tr, from, self->r.mins, self->r.maxs, to, self->s.number, mask);
		if (tr.startsolid || tr.allsolid)
			return qfalse;
		if (tr.fraction < 1.0f) {
			vec3_t landingVelocity;
			VectorMA(velocity, fminf(addSpeed, wishSpeed * t), direction, landingVelocity);
			landingVelocity[2] -= ps->gravity * t;
			if (landingVelocity[2] >= 0.0f ||
				!BotCliffLandingSafe(self, &tr, direction, landingVelocity,
					wishSpeed, BotCliffCommandSeconds(self, cmd), mask))
				return qfalse;
			*flightTime = t;
			return qtrue;
		}
		VectorCopy(to, from);
	}
	return qfalse;
}

static void BotHandleCliffSafety(bot_state_t *bs, usercmd_t *cmd, qboolean jetpackLaunch)
{
	if (!bs || !cmd || bs->client < 0 || bs->client >= MAX_CLIENTS)
		return;
	gentity_t *self = &g_entities[bs->client];
	if (!self->client || self->health <= 0)
		return;
	const playerState_t *ps = &self->client->ps;
	if (ps->pm_type != PM_NORMAL || ps->gravity <= 0 ||
		self->m_pVehicle || ps->m_iVehicleNum || self->client->noclip || self->waterlevel > 1 ||
		(ps->pm_flags & (PMF_STUCK_TO_WALL | PMF_GRAPPLE_PULL)) ||
		(ps->eFlags2 & (EF2_FLYING | EF2_HELD_BY_MONSTER)) || self->client->jetPackOn ||
		(ps->eFlags & (EF_JETPACK_ACTIVE | EF_JETPACK_FLAMING)))
		return;

	vec3_t angles = {0, SHORT2ANGLE(cmd->angles[YAW] + ps->delta_angles[YAW]), 0};
	vec3_t forward, right, direction, drift;
	AngleVectors(angles, forward, right, NULL);
	qboolean wantsMove = BotCliffCommandDirection(cmd, forward, right, direction) > 0.0f;
	const qboolean grounded = ps->groundEntityNum != ENTITYNUM_NONE;
	if (grounded)
		botCliffJumpUntil[bs->client] = 0;
	else if (botCliffJumpUntil[bs->client] > ps->commandTime) {
		// The landing proof assumes this horizontal input throughout the arc.
		// Finish that short movement commitment before resuming route/combat
		// steering; even a small direction or speed change can miss a bank.
		// Reproject the world direction so aiming remains independent.
		BotCliffSetMove(cmd, botCliffJumpDirection[bs->client], forward, right,
			botCliffJumpScale[bs->client]);
		if (botCliffJumpHoldUntil[bs->client] >= cmd->serverTime)
			cmd->upmove = 127;
		else if (cmd->upmove > 0)
			cmd->upmove = 0;
		return;
	}
	VectorCopy(ps->velocity, drift);
	drift[2] = 0.0f;
	const float speed = VectorNormalize(drift);
	if (!wantsMove && speed < 1.0f)
		return;
	int peak = abs(cmd->forwardmove) > abs(cmd->rightmove) ?
		abs(cmd->forwardmove) : abs(cmd->rightmove);
	const float moveSpeed = BG_CalculateClientSpeed(ps, cmd, cmd->serverTime,
		ps->basespeed, grounded);
	float wishSpeed = fmaxf(0.0f, moveSpeed * peak / 127.0f);
	if (cmd->upmove < 0)
		wishSpeed = fminf(wishSpeed, moveSpeed * 0.5f);
	// Pmove consumes up to one second in short substeps, even though its
	// individual move is capped separately. Bound the total travel after a
	// stalled server frame to the same 192-unit corridor that was inspected.
	const float dt = BotCliffCommandSeconds(self, cmd);
	// An automatic hop has air acceleration rather than ground friction.
	// Its momentum needs a longer warning than an ordinary walking stop.
	const float stopDistance = grounded ? speed / 6.0f :
		speed * speed / (2.0f * fmaxf(1.0f, moveSpeed));
	// Bound both current momentum and the speed this command could acquire.
	// A fresh Force-speed command must not exceed the inspected corridor just
	// because the previous grounded/backward command reported a lower speed.
	const float maxCommandSpeed = fmaxf(0.0f, fminf((180.0f - stopDistance) / dt,
		180.0f / (dt + 1.0f / 6.0f)));
	if (wantsMove && wishSpeed > maxCommandSpeed && moveSpeed > 0) {
		peak = (int)floorf(127.0f * maxCommandSpeed / moveSpeed);
		BotCliffSetMove(cmd, direction, forward, right, peak);
		wantsMove = BotCliffCommandDirection(cmd, forward, right, direction) > 0.0f;
		wishSpeed = moveSpeed * peak / 127.0f;
	}
	// A current private route has already capped its integer command and
	// checked at least 24 units of support. Requiring an unrelated 32-unit
	// minimum here can look beyond its next corner and reverse a safe approach.
	// Only the matching grounded command shares that minimum; actual momentum,
	// command duration and stopping distance still demand any longer corridor.
	float minimumReach = 32.0f;
	if (grounded && wantsMove && !jetpackLaunch && cmd->upmove <= 0) {
		vec3_t routeDirection;
		float routeSpeed;
		qboolean routeDuck;
		if (G_CrowdGroundCommand(self, routeDirection, &routeSpeed, &routeDuck) &&
			routeSpeed > 0.0f && DotProduct(direction, routeDirection) > 0.99f)
			minimumReach = 24.0f;
	}
	const float reach = fminf(192.0f, fmaxf(minimumReach,
		fmaxf(speed, wishSpeed) * dt + fmaxf(stopDistance, wishSpeed / 6.0f) + 12.0f));
	const qboolean safeIntent = !wantsMove ||
		G_CheckGroundPath(self, direction, reach, BOT_MAX_SAFE_DROP) ||
		BotLiftCommandPath(bs, direction, reach);
	qboolean safeDrift = speed < 1.0f;
	if (!safeDrift) {
		if (wantsMove && DotProduct(direction, drift) > 0.99f)
			safeDrift = safeIntent;
		else
			safeDrift = G_CheckGroundPath(self, drift,
				fminf(192.0f, fmaxf(24.0f, speed * dt + stopDistance + 12.0f)), BOT_MAX_SAFE_DROP) ||
				BotLiftCommandPath(bs, drift,
				fminf(192.0f, fmaxf(24.0f, speed * dt + stopDistance + 12.0f)));
	}
    // Restore the old jetpack gap-assistance decision that Cliff/Crowd's
    // guard replacement dropped. A pending launch only keeps upward input:
    // unsupported horizontal ground travel stays blocked until real flight.
    if ((!safeIntent || !safeDrift) && (!grounded || !(ps->pm_flags & PMF_JUMP_HELD)) &&
        BotHasJetpack(bs) && BotMeasureHeadroom(bs, self) > BOT_JP_MIN_HEADROOM &&
        BotJetpackCanStart(self)) {
        botJetpackFlyUntil[bs->client] = level.time + 3500;
        botJetpackRetryUntil[bs->client] = level.time + BOT_JP_RETRY_COOLDOWN;
        cmd->upmove = 127;
        if (BotEnsureJetpackOn(bs, self))
            return;
        jetpackLaunch = grounded;
    }
	float flightTime = 0.0f;
	// Pmove removes ground-only fatigue/backpedal penalties after takeoff.
	// Forecast its actual airborne speed while retaining the same command
	// magnitude; reapplying a ground penalty in midair can miss a good bank.
	const float jumpWishSpeed = grounded && cmd->upmove > 0 ?
		BG_CalculateClientSpeed(ps, cmd, cmd->serverTime, ps->basespeed, qfalse) * peak / 127.0f : 0.0f;
	if (grounded && !jetpackLaunch && wantsMove && BotCliffHasSafeJump(bs, cmd, direction, jumpWishSpeed, &flightTime)) {
		// Store exactly the input used by the landing proof. An unrelated
		// recovery hop cannot resume a different route direction in midair.
		botCliffJumpUntil[bs->client] = ps->commandTime + (int)ceilf(1000.0f * flightTime) + 250;
		botCliffJumpScale[bs->client] = peak;
		botCliffJumpHoldUntil[bs->client] = 0;
		if (BotCliffCanForceJump(bs, cmd)) {
			int holdUntil = cmd->serverTime;
			if (bs->jumpHoldTime > holdUntil) holdUntil = bs->jumpHoldTime;
			if (bs->jumpTime > holdUntil) holdUntil = bs->jumpTime;
			botCliffJumpHoldUntil[bs->client] = holdUntil;
		}
		VectorCopy(direction, botCliffJumpDirection[bs->client]);
		return;
	}
	// An invalid jump can begin while its first walking step is supported.
	// Recovery hops need the same landing proof: running momentum can carry
	// them much farther than the ordinary walking warning distance. Retain
	// unmarked wall/step hops where the whole short ground corridor is sound
	// (the swept arc may hit the wall before Pmove rises over it).
	if (grounded && !jetpackLaunch && cmd->upmove > 0) {
		const float jumpSpan = fmaxf(speed, jumpWishSpeed) *
			(2.0f * JUMP_VELOCITY / ps->gravity + 0.25f) + 12.0f;
		if (BotCliffHasJumpRoute(bs) || jumpSpan > 192.0f ||
			!G_CheckGroundPath(self, direction, fmaxf(32.0f, jumpSpan), BOT_MAX_SAFE_DROP))
			cmd->upmove = 0;
	}
	if (safeIntent && safeDrift)
		return;

	// Change the finished command, not one of its two contributing inputs.
	// Attack, use, weapon choice, view angles and crouch remain untouched.
	cmd->forwardmove = cmd->rightmove = 0;
	// An airborne up command can be Force-fall or jetpack rescue. The guard
	// owns unsafe horizontal steering; it cancels only a new ground takeoff.
	if (grounded && cmd->upmove > 0 && !jetpackLaunch)
		cmd->upmove = 0;
    if (grounded && jetpackLaunch)
        return; // take off vertically; actual flight owns steering next update
	if (!safeDrift) {
		// Coasting can carry a bot over the lip even after its input stops.
		// Apply an ordinary opposing movement command only over checked floor.
		vec3_t back;
		VectorScale(drift, -1.0f, back);
		const float backReach = fmaxf(16.0f, fminf(64.0f, speed * dt));
		BotCliffSetMove(cmd, back, forward, right, 127);
		const float brakeSpeed = BG_CalculateClientSpeed(ps, cmd, cmd->serverTime,
			ps->basespeed, grounded);
		const int brakeCap = brakeSpeed > 0 ?
			(int)fminf(127.0f, floorf(127.0f * backReach / (brakeSpeed * dt))) : 0;
		BotCliffSetMove(cmd, back, forward, right, brakeCap);
		BotCliffCommandDirection(cmd, forward, right, back);
		if (!G_CheckGroundPath(self, back, backReach, BOT_MAX_SAFE_DROP))
			cmd->forwardmove = cmd->rightmove = 0;
	} else if (bs->wpCurrent && wantsMove) {
		// Combat/avoidance can drift sideways off an otherwise sound bridge.
		// Recover toward the authored route only if that exact command is safe.
		vec3_t route;
		VectorSubtract(bs->wpCurrent->origin, ps->origin, route);
		route[2] = 0.0f;
		if (VectorNormalize(route) > 1.0f && DotProduct(route, direction) < 0.99f) {
			BotCliffSetMove(cmd, route, forward, right, peak);
			const float routeSpeed = BG_CalculateClientSpeed(ps, cmd, cmd->serverTime,
				ps->basespeed, grounded);
			const int routeCap = routeSpeed > 0 ? (int)fminf(peak,
				floorf(127.0f * maxCommandSpeed / routeSpeed)) : 0;
			BotCliffSetMove(cmd, route, forward, right, routeCap);
			BotCliffCommandDirection(cmd, forward, right, route);
			const float routeWish = routeSpeed * routeCap / 127.0f;
			const float routeReach = fminf(192.0f, fmaxf(32.0f,
				fmaxf(speed, routeWish) * dt + fmaxf(stopDistance, routeWish / 6.0f) + 12.0f));
			if (!G_CheckGroundPath(self, route, routeReach, BOT_MAX_SAFE_DROP))
				cmd->forwardmove = cmd->rightmove = 0;
		}
	}
	// The unchanged route planner can choose another approach to a missing
	// deck. Never keep a blind 900ms backpedal that might cross a second edge.
	if (!safeIntent && !cmd->forwardmove && !cmd->rightmove &&
        !((cmd->buttons & BUTTON_GRAPPLE) && BotGrappleTraversalActive(bs))) {
		if (grounded && bs->wpCurrent &&
			!bs->wpCurrent->forceJumpTo &&
			!(bs->wpCurrent->flags & (WPFLAG_JUMP | WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC)) &&
			!bs->forceMove_Forward && !bs->forceMove_Right && !bs->forceMove_Up &&
			G_CrowdWalker(self))
			botGroundEntryProbes[bs->client].until = level.time + 2000;
		bs->wpDestIgnoreTime = level.time + 1200;
		bs->wpSeenTime = 0;
	}
}

// Let ordinary route followers and stationary firing actors share the same
// temporary clearance requests as NPCs. Applying the result to the composed
// command keeps attack/aim intact and prevents the old one-frame sidestep from
// immediately collapsing back into a crowded pillar or doorway. A route's jump
// marker alone does not reserve the ground around it: only an actual takeoff
// or active Force-jump keeps ownership while approaching that waypoint.
static qboolean BotCrowdOwnsGroundMove(const bot_state_t *bs, qboolean jumping)
{
	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS ||
		bs->forceMove_Forward || bs->forceMove_Right || bs->forceMove_Up ||
		(BotCliffHasJumpRoute(bs) && jumping) ||
		(bs->wpCurrent && (bs->wpCurrent->flags & WPFLAG_NOMOVEFUNC) && bs->beStill > level.time) ||
		(bs->wpCurrent && bs->wpCurrent == bs->liftWaitWaypoint && bs->liftWaitUntil > level.time))
		return qfalse;
	// An upcoming lift marker does not own the whole approach corridor.
	// Followers and stationary firing actors still need to request/answer
	// clearance before boarding. Only a live boarding lease or active
	// NOMOVEFUNC hold owns that command; G_CrowdWalker excludes actual riders.
	return G_CrowdWalker(&g_entities[bs->client]);
}

// R189: when a fighting bot repeatedly sends the same ground movement but
// makes no real displacement, stop advertising that as a *flowing* convoy.
// Its physical command is unchanged; the shared crowd arbiter can then ask
// it to clear a supported shoulder for the bots/NPCs queued behind it.
// Ordinary authored route marchers keep their R188 column priority.
typedef struct {
    int mapStart, spawn, sampledAt, stillSince;
    vec3_t position;
} botTrafficPark_t;
static botTrafficPark_t botTrafficPark[MAX_CLIENTS];

static qboolean BotTrafficStationaryCombat(bot_state_t *bs)
{
    const int n = bs->client;
    const playerState_t *ps = &g_entities[n].client->ps;
    botTrafficPark_t *track = &botTrafficPark[n];
    const int spawn = ps->persistant[PERS_SPAWN_COUNT];
    if (track->mapStart != level.startTime || track->spawn != spawn ||
        !track->sampledAt || track->sampledAt > level.time) {
        memset(track, 0, sizeof(*track));
        track->mapStart = level.startTime;
        track->spawn = spawn;
        track->sampledAt = track->stillSince = level.time ? level.time : 1;
        VectorCopy(ps->origin, track->position);
        return qfalse;
    }
    if (level.time - track->sampledAt >= 250) {
        vec3_t delta;
        VectorSubtract(ps->origin, track->position, delta);
        if (delta[0]*delta[0] + delta[1]*delta[1] >= 100 ||
            fabsf(delta[2]) > 24)
            track->stillSince = level.time;
        track->sampledAt = level.time;
        VectorCopy(ps->origin, track->position);
    }
    return level.time - track->stillSince >= 1500;
}

static void BotHandleCrowdMove(bot_state_t *bs, usercmd_t *cmd, const vec3_t trafficIntent)
{
	if (!cmd || !BotCrowdOwnsGroundMove(bs, cmd->upmove > 0 ||
		(bs && bs->forceJumping > level.time)))
		return;
	gentity_t *self = &g_entities[bs->client];
	if (!self->client)
		return;
	const playerState_t *ps = &self->client->ps;
	vec3_t angles = {0, SHORT2ANGLE(cmd->angles[YAW] + ps->delta_angles[YAW]), 0};
	vec3_t forward, right, desired, goal, out;
	AngleVectors(angles, forward, right, NULL);
	if (BotCliffCommandDirection(cmd, forward, right, desired) == 0.0f) {
		// The older body-recovery layer may safely stop this command when
		// neither shoulder fits. Keep its original travel intent for the
		// shared queue solver: treating this follower as voluntarily idle
		// loses the blocker request and can park the entire narrow file.
		VectorCopy(trafficIntent, desired);
	}
    // A close-combat shooter may keep trying to strafe in place while the
    // actual player hull has not advanced for several seconds. The R188
    // same-heading optimization otherwise treats it as an advancing leader
    // and never sends it a clearance request. Update *traffic classification*
    // only: do not remove its weapon fire or change its strategic waypoints.
    if (!bs->wpCamping && bs->beStill <= level.time &&
        bs->currentEnemy && bs->currentEnemy->health > 0 && bs->frame_Enemy_Vis &&
        BotTrafficStationaryCombat(bs))
        VectorClear(desired);
	if (bs->wpCurrent)
		VectorCopy(bs->wpCurrent->origin, goal);
	else if (bs->wpDestination)
		VectorCopy(bs->wpDestination->origin, goal);
	else
		VectorMA(ps->origin, 192, desired, goal);
	if (!G_CrowdAvoidMove(self, desired, goal, out)) {
		// A queued finite route repair can retain an already acquired crouch
		// without claiming horizontal input. The limiter leaves native movement
		// untouched when no current private command owns it.
		G_ApplyCrowdGroundMoveLimit(self, cmd);
		return;
	}
	int peak = abs(cmd->forwardmove) > abs(cmd->rightmove) ?
		abs(cmd->forwardmove) : abs(cmd->rightmove);
	if (!peak) peak = (cmd->buttons & BUTTON_WALKING) ? 46 : 80;
	BotCliffSetMove(cmd, out, forward, right, peak);
	if (cmd->upmove > 0) cmd->upmove = 0;
	G_ApplyCrowdGroundMoveLimit(self, cmd);
	// The native sampler must observe actual displacement. Repeatedly
	// accepting a side/wait decision is not progress, and resetting its clock
	// here used to hide a blocked detour forever. Its live-body branch keeps
	// the strategic route while ordinary geometry stalls can still recover.
	// A supported sideways clearance can make real progress without reducing
	// distance to the original waypoint; accept measured movement, not the
	// mere fact that another avoidance decision was returned.
	vec3_t displacement;
	VectorSubtract(ps->origin, botLastPos[bs->client], displacement);
	displacement[2] = 0;
	if (VectorLengthSquared(displacement) >= BOT_STUCK_MINMOVE * BOT_STUCK_MINMOVE)
		botStuckTime[bs->client] = 0;
}

static qboolean BotDirectMoveWouldFatalDrop(bot_state_t *bs, const vec3_t dir)
{
	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS)
		return qfalse;
	gentity_t *self = &g_entities[bs->client];
	if (!self->client)
		return qfalse;
	const playerState_t *ps = &self->client->ps;
	// Airborne steering and requested route jumps are checked after all bot
	// inputs have been composed. Inventory alone never exempts a walking bot.
	if (ps->pm_type != PM_NORMAL || ps->groundEntityNum == ENTITYNUM_NONE ||
		ps->gravity <= 0 || self->m_pVehicle || ps->m_iVehicleNum || self->client->noclip ||
		self->waterlevel > 1 || (ps->pm_flags & (PMF_STUCK_TO_WALL | PMF_GRAPPLE_PULL)) ||
		(ps->eFlags2 & (EF2_FLYING | EF2_HELD_BY_MONSTER)) || self->client->jetPackOn ||
		(ps->eFlags & (EF_JETPACK_ACTIVE | EF_JETPACK_FLAMING)) ||
        BotForceTraversalActive(bs) || BotGrappleTraversalActive(bs) ||
		(BotCliffHasJumpRoute(bs) && (bs->jumpTime > level.time ||
		bs->jumpHoldTime > level.time || bs->forceJumping > level.time)))
		return qfalse;
	vec3_t direction = {dir[0], dir[1], 0};
	if (VectorNormalize(direction) == 0.0f)
		return qfalse;
	return !G_CheckGroundPath(self, direction, BOT_DROP_CHECK_DIST, BOT_MAX_SAFE_DROP);
}

static qboolean BotDirectSafeMove(bot_state_t *bs, const vec3_t dir, float speed)
{
	vec3_t moveDir;

	if (!bs)
		return qfalse;
	if (BotDirectMoveWouldFatalDrop(bs, dir)) {
		/* R192: this earlier guard rejects the command before EA_Move. The
		 * final cliff guard otherwise never sees the failed chase, especially
		 * while a close visible enemy legitimately suppresses route liveness.
		 * Record intent only; the composed-input observer below decides whether
		 * this became a sustained idle rather than a valid alternate move. */
		if (bs->client >= 0 && bs->client < MAX_CLIENTS)
			botGroundEntryProbes[bs->client].directVetoAt = level.time;
		return qfalse;
	}

	// trap_EA_Move takes a non-const vec3_t; copy the read-only direction
	// locally to avoid MSVC C4090 without changing behavior.
	VectorCopy(dir, moveDir);
	trap_EA_Move(bs->client, moveDir, speed);
	return qtrue;
}

/* A rejected direct chase is not an intentional firing/camping hold. After
 * a bounded grounded pause, reuse the existing supported-entry search while
 * preserving the enemy, strategic destination and normal attack decisions.
 * No physical movement or new route is invented here. */
static void BotObserveDirectGroundVeto(bot_state_t *bs, const bot_input_t *bi)
{
	if (!bs || !bi || bs->client < 0 || bs->client >= MAX_CLIENTS)
		return;
	botGroundEntryProbe_t *probe = &botGroundEntryProbes[bs->client];
	gentity_t *self = &g_entities[bs->client];
	vec3_t direction;
	/* BotUpdateInput also runs between scheduled AI decisions. Keep that
	 * decision valid at deliberately low bot_fps; BotAI clears it before
	 * composing every new decision, including an intentional combat hold. */
	int freshness = BotAI_GetEffectiveThinkMsec() + 100;
	if (freshness < 350)
		freshness = 350;
	if (!probe->directVetoAt || probe->directVetoAt > level.time ||
		level.time - probe->directVetoAt > freshness || !bs->wpCurrent ||
		!bs->wpCurrent->inuse || bs->wpCamping || bs->beStill > level.time ||
		bs->forceMove_Forward || bs->forceMove_Right || bs->forceMove_Up ||
		bs->wpCurrent->forceJumpTo ||
		(bs->wpCurrent->flags & (WPFLAG_JUMP | WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC)) ||
		!G_CrowdWalker(self) || BotForceTraversalActive(bs) ||
		BotJetpackOwnsMovement(bs) || BotGrappleTraversalActive(bs) ||
		G_AILiftOwnsClient(bs->client) || BotInputHorizontalDirection(bi, direction)) {
		probe->directVetoSince = 0;
		return;
	}
	if (!probe->directVetoSince ||
		DistanceSquared(probe->directVetoOrigin, self->client->ps.origin) >= 8.0f * 8.0f) {
		probe->directVetoSince = level.time ? level.time : 1;
		VectorCopy(self->client->ps.origin, probe->directVetoOrigin);
		return;
	}
	if (level.time - probe->directVetoSince < 750)
		return;
	probe->until = level.time + 2000;
	probe->directVetoSince = 0;
	bs->wpSeenTime = 0;
}

static qboolean BotDirectSafeButtonMove(bot_state_t *bs, int moveFlag)
{
	vec3_t fwd, right, dir;
	vec3_t angles;

	if (!bs)
		return qfalse;

	VectorCopy(bs->viewangles, angles);
	angles[PITCH] = 0.0f;
	angles[ROLL] = 0.0f;
	AngleVectors(angles, fwd, right, NULL);
	VectorClear(dir);

	switch (moveFlag)
	{
	case ACTION_MOVEFORWARD:
		VectorCopy(fwd, dir);
		break;
	case ACTION_MOVEBACK:
		VectorScale(fwd, -1.0f, dir);
		break;
	case ACTION_MOVERIGHT:
		VectorCopy(right, dir);
		break;
	case ACTION_MOVELEFT:
		VectorScale(right, -1.0f, dir);
		break;
	default:
		return qfalse;
	}

	if (BotDirectMoveWouldFatalDrop(bs, dir))
		return qfalse;

	switch (moveFlag)
	{
	case ACTION_MOVEFORWARD:
		trap_EA_MoveForward(bs->client);
		break;
	case ACTION_MOVEBACK:
		trap_EA_MoveBack(bs->client);
		break;
	case ACTION_MOVERIGHT:
		trap_EA_MoveRight(bs->client);
		break;
	case ACTION_MOVELEFT:
		trap_EA_MoveLeft(bs->client);
		break;
	}

	return qtrue;
}

static void BotHandleLedgeHold(bot_state_t *bs, bot_input_t *bi)
{
	gentity_t *self;
	int clientNum, now;

	if (!bs || !bi)
		return;

	clientNum = bs->client;
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
		return;

	self = &g_entities[clientNum];
	if (!self || !self->client)
		return;

	now = level.time;

	// If we recently decided to drop, keep holding the drop inputs briefly.
	if (botLedgeForceDropUntil[clientNum] > now)
	{
		bi->actionflags &= ~(ACTION_MOVEFORWARD | ACTION_MOVELEFT | ACTION_MOVERIGHT);
		bi->actionflags |= ACTION_MOVEBACK;
		bi->actionflags |= ACTION_CROUCH; // crouch/back tends to release ledge hangs
		return;
	}

	if (bs->cur_ps.pm_flags & PMF_STUCK_TO_WALL)
	{
		qboolean inLedgeMove = BG_InLedgeMove(bs->cur_ps.legsAnim);

		// Track hang start / vertical progress while stuck-to-wall (ledge or wall cling)
		if (botLedgeHangStart[clientNum] <= 0 || botLedgeHangStart[clientNum] > now)
		{
			botLedgeHangStart[clientNum] = now;
			botLedgeLastZ[clientNum] = (int)bs->origin[2];
		}
		else
		{
			int zNow = (int)bs->origin[2];
			if (zNow > botLedgeLastZ[clientNum] + BOT_LEDGE_PROGRESS_EPS_Z)
			{
				// Making upward progress; refresh timer
				botLedgeHangStart[clientNum] = now;
				botLedgeLastZ[clientNum] = zNow;
			}
		}

		// Avoid sideways dithering while stuck to walls; it looks stupid and often causes loops.
		bi->actionflags &= ~(ACTION_MOVELEFT | ACTION_MOVERIGHT);
		bi->actionflags &= ~ACTION_CROUCH;

			// Default: try to climb/advance rather than oscillate.
		bi->actionflags |= ACTION_MOVEFORWARD;
		bi->actionflags &= ~ACTION_MOVEBACK;

		// If we've been stuck to a wall for too long without making progress, escape:
		// Prefer jetpack/grapple recovery; otherwise drop and reroute.
		{
			const int maxHang = inLedgeMove ? BOT_LEDGE_MAX_HANG_MS : 1200;
			if (now - botLedgeHangStart[clientNum] > maxHang)
			{
				// Try jetpack to pop up
				if (BotHasJetpack(bs))
				{
					bi->actionflags |= ACTION_JUMP;
					botLedgeHangStart[clientNum] = now; // give it another window
					return;
				}

				// Try grapple to save/transition
				if (BotHasGrapple(bs))
				{
					bi->actionflags |= ACTION_GRAPPLE;
					botLedgeHangStart[clientNum] = now;
					return;
				}

				// Otherwise drop off the wall/ledge so we don't hang forever, and force reroute.
				botLedgeForceDropUntil[clientNum] = now + BOT_LEDGE_FORCE_DROP_MS;
				bs->wpDestIgnoreTime = now + 1200;
				bs->wpSeenTime = 0;
				return;
			}
		}

		return;
	}

	// Not ledge-hanging: clear timers
	botLedgeHangStart[clientNum] = 0;
	botLedgeLastZ[clientNum] = 0;
}

/*
==============
BotUpdateInput
==============
*/
//[AotCAI]
//[VoiceEvents][EnhancedImpliment]
//int		talk_time[MAX_CLIENTS];	//debouncer for taunting enemies
//[/VoiceEvents][EnhancedImpliment]
int		walktime[MAX_CLIENTS];	//timer for walking
qboolean visible (gentity_t *self, gentity_t *other)
{ // From TAB/OJP AOTC bot code: line-of-sight check for bot combat decisions.
    vec3_t spot1, spot2;
    trace_t tr;
    gentity_t *traceEnt;

    if (!self || !other)
        return qfalse;

    if (!other->client || !self->client)
        return qfalse;

    VectorCopy(self->r.currentOrigin, spot1);
    spot1[2] += 48;

    VectorCopy(other->r.currentOrigin, spot2);
    spot2[2] += 48;

    trap_Trace(&tr, spot1, NULL, NULL, other->r.currentOrigin, self->s.number, MASK_SHOT);

    traceEnt = &g_entities[tr.entityNum];
    if (traceEnt == other)
        return qtrue;

    return qfalse;
}

//[/AotCAI]

// -----------------------------------------------------------------
// Bot type helpers
// -----------------------------------------------------------------
static qboolean BotStyle_IsBurstWeapon(int weap)
{
    switch (weap)
    {
        case WP_BRYAR_PISTOL:
        case WP_BRYAR_OLD:
        case WP_BLASTER:
        case WP_DISRUPTOR:
        case WP_BOWCASTER:
        case WP_REPEATER:
        case WP_DEMP2:
        case WP_FLECHETTE:
        case WP_CONCUSSION:
            return qtrue;
        default:
            break;
    }
    return qfalse;
}

// ---------------------------------------------------------------------------
// OBP R96 route liveness guard.
//
// A number of older AI branches can return after EA_ResetInput/without issuing
// EA_Move for the current think.  When a bot still has a valid authored route,
// is not in a legitimate wait/camp/close-combat state, and the retrieved botlib
// input contains no movement vector, restore the route vector directly in the
// current bot_input_t.  This is intentionally a liveness fallback only; it does
// not choose destinations or bypass PassWayCheck/waypoint acquisition.
// ---------------------------------------------------------------------------
static void BotEnsureRouteLiveness(bot_state_t *bs, bot_input_t *bi)
{
    vec3_t routeDir;
    gentity_t *self;

    if (!bs || !bi || !bs->wpCurrent)
        return;
    if (bs->client < 0 || bs->client >= MAX_CLIENTS)
        return;

    self = &g_entities[bs->client];
    if (!self->inuse || !self->client || self->health <= 0 || bs->cur_ps.pm_type == PM_DEAD)
        return;

    // Legitimate stationary states must remain stationary.
    if (bs->wpCamping ||
        (bs->liftWaitWaypoint && bs->liftWaitUntil > level.time) ||
        (bs->wpCurrent->flags & (WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC)) ||
        ((bs->cur_ps.pm_flags & PMF_STUCK_TO_WALL) && BG_InLedgeMove(bs->cur_ps.legsAnim)) ||
        (bs->cur_ps.groundEntityNum != ENTITYNUM_NONE &&
         bs->cur_ps.groundEntityNum < ENTITYNUM_MAX_NORMAL &&
         g_entities[bs->cur_ps.groundEntityNum].s.eType == ET_MOVER) ||
        bs->jumpTime > level.time)
    {
        return;
    }

    // Close visible combat can intentionally own local locomotion.
    if (bs->currentEnemy && bs->frame_Enemy_Vis && bs->frame_Enemy_Len < 192.0f)
        return;

    // The normal route command already exists; do not touch it.
    if (bi->speed > 1.0f && VectorLengthSquared(bi->dir) > 0.0001f)
        return;

    // A stale generic beStill must not park a healthy route bot indefinitely.
    if (bs->beStill > level.time)
        bs->beStill = 0;

    VectorSubtract(bs->wpCurrent->origin, bs->origin, routeDir);
    routeDir[2] = 0.0f;
    if (VectorNormalize(routeDir) < 0.01f)
        return;

    VectorCopy(routeDir, bi->dir);
    bi->speed = 400.0f;
}

// Cliff/Crowd replaced the old late guard and dropped its high-hook rescue.
// The main grapple handler looks along aim; this check follows the actual
// composed travel direction, which can differ while strafing toward a route.
// It only requests a native shot. Final cliff safety still brakes unsupported
// ground travel until the real hook has attached and PMF_GRAPPLE_PULL is set.
static qboolean BotTryGrappleGapTraversal(bot_state_t *bs, bot_input_t *bi)
{
    const int clientNum = bs->client;
    gentity_t *self = &g_entities[clientNum];
    if ((bi->actionflags & ACTION_GRAPPLE) || botGrappleActive[clientNum] ||
        !BotGrappleCanStart(self) || botNextGrappleDecision[clientNum] > level.time ||
        botNextGrappleGapDecision[clientNum] > level.time || botGrappleRetryUntil[clientNum] > level.time ||
        botGrappleUseCooldownUntil[clientNum] > level.time ||
        self->client->ps.groundEntityNum == ENTITYNUM_NONE ||
        (self->client->ps.pm_flags & PMF_STUCK_TO_WALL))
        return qfalse;
    vec3_t direction, hook;
    if (!BotInputHorizontalDirection(bi, direction))
        return qfalse;
    botNextGrappleGapDecision[clientNum] = level.time + BOT_GRAPPLE_DECIDE_INTERVAL;
    if (G_CheckGroundPath(self, direction, BOT_DROP_CHECK_DIST, BOT_MAX_SAFE_DROP) ||
        !BotSelectGrappleTarget(bs, self, bi, 360.0f, BOT_GRAPPLE_GAP_HOOK_DZ, hook))
        return qfalse;
    BotStartGrapple(bs, self, bi, hook, 100, 1200, 250);
    return qtrue;
}

static qboolean BotInputOwnsAbilityMovement(const bot_state_t *bs, const bot_input_t *bi)
{
    const playerState_t *ps = &g_entities[bs->client].client->ps;
    const qboolean forceInput = (bi->actionflags & (ACTION_JUMP | ACTION_DELAYEDJUMP)) ||
        ((bi->actionflags & ACTION_FORCEPOWER) && ps->fd.forcePowerSelected == FP_LEVITATION) ||
        (ps->groundEntityNum == ENTITYNUM_NONE &&
        ((ps->fd.forcePowersActive & (1 << FP_LEVITATION)) || ps->forceJumpFlip));
    return (forceInput && BotForceTraversalActive(bs)) ||
        ((bi->actionflags & ACTION_GRAPPLE) && BotGrappleTraversalActive(bs));
}

static int BotVehicleAttackButtonMask(const bot_state_t *bs)
{
	const gentity_t *self = &g_entities[bs->client];
	int mask = BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_FORCEGRIP |
		BUTTON_FORCE_LIGHTNING | BUTTON_FORCE_DRAIN | BUTTON_SABERTHROW | BUTTON_THERMALTHROW;
	if (self->client &&
		(self->client->ps.fd.forcePowerSelected == FP_PUSH ||
		 self->client->ps.fd.forcePowerSelected == FP_PULL ||
		 self->client->ps.fd.forcePowerSelected == FP_TELEPATHY ||
		 self->client->ps.fd.forcePowerSelected == FP_GRIP ||
		 self->client->ps.fd.forcePowerSelected == FP_LIGHTNING ||
		 self->client->ps.fd.forcePowerSelected == FP_DRAIN))
		mask |= BUTTON_FORCEPOWER;
	return mask;
}

static qboolean BotDropInvalidVehicleEnemy(bot_state_t *bs)
{
	gentity_t *self;
	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS ||
		!G_IsVehicleEntity(bs->currentEnemy) || PassStandardEnemyChecks(bs, bs->currentEnemy))
		return qfalse;
	self = &g_entities[bs->client];
	if (self->health <= 0 || bs->cur_ps.pm_type == PM_DEAD) return qfalse;
	bs->currentEnemy = NULL;
	bs->frame_Enemy_Vis = 0;
	bs->enemySeenTime = 0;
	bs->doAttack = bs->doAltAttack = bs->doSaberThrow = 0;
	bs->altChargeTime = 0;
	bs->lastucmd.buttons &= ~BotVehicleAttackButtonMask(bs);
	botBurstFireUntil[bs->client] = botBurstFireCooldownUntil[bs->client] = 0;
	G_AIOrdnanceCancel(self);
	G_CancelAIWeaponCharge(self);
	return qtrue;
}

static void BotFilterVehicleFireInput(bot_state_t *bs, bot_input_t *input)
{
	if (BotDropInvalidVehicleEnemy(bs)) botVehicleFireSuppressed[bs->client] = qtrue;
	if (botVehicleFireSuppressed[bs->client])
	{
		input->actionflags &= ~(ACTION_ATTACK | ACTION_ALT_ATTACK | ACTION_SABERTHROW |
			ACTION_THERMALTHROW | ACTION_BACKPACKROCKET);
		if (BotVehicleAttackButtonMask(bs) & BUTTON_FORCEPOWER)
			input->actionflags &= ~ACTION_FORCEPOWER;
	}
}

void BotUpdateInput(bot_state_t *bs, int time, int elapsed_time) {
	bot_input_t bi;
	qboolean liftMove = qfalse;
	int j;
	vec3_t fwd, right, up, trafficIntent;
    qboolean jetpackLaunch = qfalse, jetpackMove = qfalse, abilityMove = qfalse;

	memset(&bi, 0, sizeof(bi));

	//add the delta angles to the bot's current view angles
	for (j = 0; j < 3; j++) {
		bs->viewangles[j] = AngleMod(bs->viewangles[j] + SHORT2ANGLE(bs->cur_ps.delta_angles[j]));
	}
	//change the bot view angles
	//[TABBot]
	//the current turn speed blows.
	if(bs->settings.botType == BOT_TAB || bs->settings.botType == BOT_HYBRID)
	{
		BotChangeViewAngles(bs, (float) 2 * elapsed_time / 1000);
	}
	else
	{
		BotChangeViewAngles(bs, (float) elapsed_time / 1000);
	}
	//BotChangeViewAngles(bs, (float) elapsed_time / 1000);
	//[/TABBot]

	//retrieve the bot input
	trap_EA_GetInput(bs->client, (float) time / 1000, &bi);
	BotFilterVehicleFireInput(bs, &bi);

    // Suppress incidental hops while riding a lift, not a real Force/hook
    // traversal already requested by the route or an attached hook.
    if (BotOnMover(bs) && !BotInputOwnsAbilityMovement(bs, &bi))
    {
        bi.actionflags &= ~(ACTION_JUMP|ACTION_DELAYEDJUMP);
    }
	//respawn hack
	if (bi.actionflags & ACTION_RESPAWN) {
		if (bs->lastucmd.buttons & BUTTON_ATTACK) bi.actionflags &= ~(ACTION_RESPAWN|ACTION_ATTACK);
	}

	//[AotCAI]
	if(bs->settings.botType == BOT_AOTC || bs->settings.botType == BOT_HYBRID)
	{
		if ( bs->currentEnemy 
			&& bs->currentEnemy->client
			&& bs->currentEnemy->health > 0
			&& bs->jumpTime <= level.time // Don't walk during jumping...
			&& (DistanceSquared(g_entities[bs->cur_ps.clientNum].r.currentOrigin, bs->currentEnemy->r.currentOrigin) < (300.0f * 300.0f) || walktime[bs->cur_ps.clientNum] > level.time) )
		{
			if ( bs->frame_Enemy_Vis || walktime[bs->cur_ps.clientNum] > level.time )
			{// Unique1 Added. Make bots with an enemy walk...
				//[VoiceEvents][EnhancedImpliment]
				/*
				if (walktime[bs->cur_ps.clientNum] < level.time && talk_time[bs->cur_ps.clientNum] < level.time)
				{// A new enemy.. Taunt them.
					G_BotVoiceEvent( &g_entities[bs->cur_ps.clientNum] );
					talk_time[bs->cur_ps.clientNum] = level.time + Q_irand(30000, 60000);
				}
				*/
				//[/VoiceEvents][EnhancedImpliment]

				bi.actionflags |= ACTION_WALK;
				if (DistanceSquared(bs->origin, bs->currentEnemy->r.currentOrigin) < 300.0f * 300.0f)
					walktime[bs->cur_ps.clientNum] = level.time + 400;
			}
			else
			{// Reset.
				walktime[bs->cur_ps.clientNum] = 0;
			}
		}
		else
		{// Reset.
			walktime[bs->cur_ps.clientNum] = 0;
		}
	}
	//[/AotCAI]

	//[SaberSys]
	if (bs->doSaberThrow)
	{
		bi.actionflags |= ACTION_SABERTHROW;
	}
	
	//RAFIXME - Hack to prevent the bots from using fakes all the time
	if(1)
	{
		int curmove = g_entities[bs->client].client->ps.saberMove;
		if( PM_SaberInStart( curmove ) || PM_SaberInTransition( curmove ) )
		{
			bi.actionflags |= ACTION_ATTACK;
		}
	}
	//[/SaberSys]


	//[TABBot]
	if(bs->doWalk)
	{
		bi.actionflags |= ACTION_WALK;
	}
	//[/TABBot]


	// ----------------------------------------------------
	// Ledge hang handling:
	// If we are stuck to a wall in a ledge move (grab/hold),
	// push MOVEFORWARD so PM_AdjustAngleForWallGrap will
	// trigger the pull-up (BOTH_LEDGE_MERCPULL) instead of
	// hanging forever.
	// ----------------------------------------------------
	if ((bs->cur_ps.pm_flags & PMF_STUCK_TO_WALL) &&
		BG_InLedgeMove(bs->cur_ps.legsAnim))
	{
		// Force climb intent: move forward, no back/side noise
		bi.actionflags |= ACTION_MOVEFORWARD;
		bi.actionflags &= ~(ACTION_MOVEBACK | ACTION_MOVELEFT | ACTION_MOVERIGHT);
	}
    // ----------------------------------------------------
    // Bot trooper burst-fire gating (AOTC/HYBRID)
    // Battlefront-style bots should suppress in bursts instead of holding fire forever.
    // Keep this lightweight and never touch BOT_DEFAULT.  If the firing window
    // closes mid three-round PM burst, releasing ATTACK intentionally cancels
    // the remaining rounds just like releasing the trigger for a player.
    // ----------------------------------------------------
    if ((bs->settings.botType == BOT_AOTC || bs->settings.botType == BOT_HYBRID) &&
        (bi.actionflags & ACTION_ATTACK) && !(bi.actionflags & ACTION_ALT_ATTACK) &&
        bs->cur_ps.weapon != WP_SABER && BotStyle_IsBurstWeapon(bs->cur_ps.weapon))
    {
        int now = level.time;

        // If we are in a firing window, keep shooting.
        if (now < botBurstFireUntil[bs->client])
        {
            // do nothing
        }
        else
        {
            // If we're cooling down, stop firing for a beat.
            if (now < botBurstFireCooldownUntil[bs->client])
            {
                bi.actionflags &= ~ACTION_ATTACK;
            }
            else
            {
                int burstMin, burstMax;
                int coolMin, coolMax;

                // AOTC: shorter bursts, more lane-shift feel.
                if (bs->settings.botType == BOT_AOTC)
                {
                    burstMin = 220;
                    burstMax = 420;
                    coolMin  = 160;
                    coolMax  = 300;
                }
                else
                {
                    // HYBRID: a bit more "Jedi Academy" continuous pressure.
                    burstMin = 260;
                    burstMax = 520;
                    coolMin  = 130;
                    coolMax  = 260;
                }

                botBurstFireUntil[bs->client] = now + Q_irand(burstMin, burstMax);
                botBurstFireCooldownUntil[bs->client] = botBurstFireUntil[bs->client] + Q_irand(coolMin, coolMax);
            }
        }
    }



AngleVectors(bs->viewangles, fwd, right, up);

BotHandleJetpack(bs, &bi, fwd);
    // This ownership exists only for this composed input, not from inventory
    // or an old timer alone. Recheck native eligibility and this frame's
    // actual upward flight request so death, depleted fuel and low headroom
    // cannot leave a stale exemption in the ground safety/controller layers.
    if ((bi.actionflags & ACTION_JUMP) && botJetpackFlyUntil[bs->client] > level.time &&
        !BotJetpackOwnsMovement(bs) && BotJetpackCanStart(&g_entities[bs->client])) {
        jetpackLaunch = qtrue;
        if (bs->cur_ps.groundEntityNum != ENTITYNUM_NONE &&
            (bs->cur_ps.pm_flags & PMF_JUMP_HELD)) {
            // Native jumping needs one release after a previous landing.
            bi.actionflags &= ~(ACTION_JUMP | ACTION_DELAYEDJUMP);
            jetpackLaunch = qfalse;
        }
    }
    jetpackMove = jetpackLaunch || BotJetpackOwnsMovement(bs);
BotHandleGrapple(bs, &bi, fwd);

const qboolean routeHoldAtInput = bs->beStill > level.time;
abilityMove = jetpackMove || BotInputOwnsAbilityMovement(bs, &bi);
// Route repair and ground combat overlays must not replace the chosen flight,
// Force jump, or hook direction. Aim/fire remain in their normal controllers.
if (!abilityMove) {
    BotEnsureRouteLiveness(bs, &bi);
    BotStyle_CombatFootwork(bs, &bi);
    BotR66_ApplyDangerDodge(bs, &bi, fwd, right);
    if (BotTryGrappleGapTraversal(bs, &bi))
        abilityMove = BotInputOwnsAbilityMovement(bs, &bi);
}

// Keep one recovery layer. It understands native bi.dir route movement and can
// see CONTENTS_BODY blockers, but friendly traffic never invalidates a route.
// Preserve its incoming intent locally, so an intentional short body wait
// still participates in shared clearance rather than impersonating an idle bot.
BotInputHorizontalDirection(&bi, trafficIntent);
BotObserveDirectGroundVeto(bs, &bi);
BotObserveRouteProgress(bs, &bi, abilityMove || routeHoldAtInput);
if (!abilityMove)
    BotDetectAndRecoverStuck(bs, &bi, fwd, right);
else {
    botStuckTime[bs->client] = 0;
    botLastSampleTime[bs->client] = level.time;
    VectorCopy(bs->origin, botLastPos[bs->client]);
}

	if (!abilityMove && bs->wpCurrent && bs->wpDestination && !bs->currentEnemy && !bs->wpCamping && bs->beStill <= level.time &&
		!(bs->wpCurrent->flags & (WPFLAG_JUMP | WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC | WPFLAG_DUCK)) &&
		!bs->forceMove_Up && !bs->forceMove_Forward && !bs->forceMove_Right) {
		vec3_t travel, steer;
		VectorSubtract(bs->wpCurrent->origin, bs->origin, travel);
		if (fabsf(travel[2]) <= STEPSIZE && G_PassageDirection(&g_entities[bs->client], travel, bs->wpDestination->origin, steer)) {
			bi.actionflags &= ~(ACTION_MOVEFORWARD | ACTION_MOVEBACK | ACTION_MOVELEFT | ACTION_MOVERIGHT |
				ACTION_JUMP | ACTION_DELAYEDJUMP);
			VectorCopy(steer, bi.dir);
			bi.speed = 260;
		}
	}
// No stale 220 ms move-commit overlay on top of fresh route steering.
	// Apply boarding waits after combat and stuck recovery compose their movement.
	if (!abilityMove && bs->wpCurrent && bs->wpCurrent == bs->liftWaitWaypoint && bs->liftWaitUntil > level.time &&
		bs->cur_ps.pm_type == PM_NORMAL && !(bs->cur_ps.pm_flags & PMF_STUCK_TO_WALL)) {
		bi.actionflags &= ~(ACTION_MOVEFORWARD | ACTION_MOVEBACK | ACTION_MOVELEFT |
			ACTION_MOVERIGHT | ACTION_JUMP | ACTION_DELAYEDJUMP);
		VectorCopy(bs->liftWaitDir, bi.dir);
		bi.speed = VectorLengthSquared(bi.dir) > 0 ? 200 : 0;
	}
	botLiftCommandTime[bs->client] = -1;
	if (!abilityMove)
		liftMove = BotApplyLiftMovement(bs, &bi);
	//convert the bot input to a usercmd
	BotInputToUserCommand(&bi, &bs->lastucmd, bs->cur_ps.delta_angles, time, bs->noUseTime);
    // ACTION_USE also maps to BUTTON_USE for doors. Remove only the
    // holdable-toggle half when it would switch off the selected jetpack
    // during an intentional launch/flight; other items remain untouched.
    if (jetpackMove && (bs->lastucmd.buttons & BUTTON_USE_HOLDABLE) &&
        g_entities[bs->client].client->ps.stats[STAT_HOLDABLE_ITEM] ==
            BG_GetItemIndexByTag(HI_JETPACK, IT_HOLDABLE))
        bs->lastucmd.buttons &= ~BUTTON_USE_HOLDABLE;
    if (!abilityMove && !liftMove)
	    BotHandleCrowdMove(bs, &bs->lastucmd, trafficIntent);
	BotHandleCliffSafety(bs, &bs->lastucmd, jetpackLaunch);
    /* Run ordnance after every movement overlay. The shared planner owns a
     * short aim reservation and preserves world movement while turning; it
     * launches through the native weapon helpers instead of holding a fake
     * grenade-charge button or mixing rocket fire with door-use input. */
    if (gDeactivated || bot_forgimmick.integer) {
        G_AIOrdnanceCancel(&g_entities[bs->client]);
    } else {
        gentity_t *ordnanceEnemy = PassStandardEnemyChecks(bs, bs->currentEnemy)
            ? bs->currentEnemy : NULL;
        if (G_AIOrdnanceUpdate(&g_entities[bs->client], ordnanceEnemy, &bs->lastucmd)) {
            for (j = 0; j < 3; ++j) {
                bs->viewangles[j] = AngleMod(SHORT2ANGLE(bs->lastucmd.angles[j]) +
                    SHORT2ANGLE(bs->cur_ps.delta_angles[j]));
                bs->ideal_viewangles[j] = bs->viewangles[j];
            }
        }
    }
	// An ordnance controller must not restore a queued trigger after the
	// vehicle became empty/allied while this EA command was cached.
	if (botVehicleFireSuppressed[bs->client])
		bs->lastucmd.buttons &= ~BotVehicleAttackButtonMask(bs);
	//subtract the delta angles
	for (j = 0; j < 3; j++) {
		bs->viewangles[j] = AngleMod(bs->viewangles[j] - SHORT2ANGLE(bs->cur_ps.delta_angles[j]));
	}
	

	
}

/*
==============
BotAIRegularUpdate
==============
*/
void BotAIRegularUpdate(void) {
	if (regularupdate_time < FloatTime()) {
		trap_BotUpdateEntityItems();
		regularupdate_time = FloatTime() + 0.3;
	}
}

/*
==============
RemoveColorEscapeSequences
==============
*/
void RemoveColorEscapeSequences( char *text ) {
	int i, l;

	l = 0;
	for ( i = 0; text[i]; i++ ) {
		int colorLength = Q_ColorStringLength( &text[i] );
		if ( colorLength ) {
			i += colorLength - 1;
			continue;
		}
		if (text[i] > 0x7E)
			continue;
		text[l++] = text[i];
	}
	text[l] = '\0';
}


/*
==============
BotAI
==============
*/
int BotAI(int client, float thinktime) {
	bot_state_t *bs;
	char buf[1024], *args;
	int j;
#ifdef _DEBUG
	int start = 0;
	int end = 0;
#endif

	if (!BotAI_IsValidClientIndex(client))
	{
		BotAI_Print(PRT_FATAL, "BotAI: invalid client index %d\n", client);
		return qfalse;
	}

	trap_EA_ResetInput(client);
	botVehicleFireSuppressed[client] = qfalse;

	// Get bot state
	bs = BotAI_GetState(client);
	if (!bs || !bs->inuse) {
		BotAI_Print(PRT_FATAL, "BotAI: client %d is not setup\n", client);
		return qfalse;
	}
	/* The preceding decision may have tried an unsafe direct chase. Only
	 * a fresh rejection in this decision can carry that intent forward. */
	botGroundEntryProbes[client].directVetoAt = 0;

	// Retrieve the current client state into bs->cur_ps
	BotAI_GetClientState(client, &bs->cur_ps);

	// Process any pending server commands (centerprints, scores, etc.)
	while (trap_BotGetServerCommand(client, buf, sizeof(buf))) {
		// buf = "cmd args"
		args = strchr(buf, ' ');
		if (!args) {
			continue;
		}
		*args++ = '\0';

		// Strip color codes from args
		RemoveColorEscapeSequences(args);

		if (!Q_stricmp(buf, "cp "))
		{
			/* CenterPrintf – ignored by bots */
		}
		else if (!Q_stricmp(buf, "cs"))
		{
			/* ConfigStringModified – ignored for now */
		}
		else if (!Q_stricmp(buf, "scores"))
		{
			/* Could parse scores here if needed */
		}
		else if (!Q_stricmp(buf, "clientLevelShot"))
		{
			/* ignore */
		}
	}

	// Add the delta angles to the bot's current view angles
	for (j = 0; j < 3; j++) {
		bs->viewangles[j] = AngleMod(bs->viewangles[j] + SHORT2ANGLE(bs->cur_ps.delta_angles[j]));
	}

	// Increase the local time of the bot
	bs->ltime += thinktime;
	bs->thinktime = thinktime;

	// Origin of the bot
	VectorCopy(bs->cur_ps.origin, bs->origin);

	// Eye coordinates of the bot
	VectorCopy(bs->cur_ps.origin, bs->eye);
	bs->eye[2] += bs->cur_ps.viewheight;

#ifdef _DEBUG
	start = trap_Milliseconds();
#endif

	/*
	 * Bot type dispatch:
	 * ------------------
	 * All variants ultimately run through StandardBotAI.
	 * TAB / HYBRID / AOTC wrappers are allowed to tweak
	 * behaviour flags, movement, etc., but they MUST NOT
	 * change weapon/item/force weights or skill assignment.
	 */
	switch (bs->settings.botType)
	{
	case BOT_TAB:
		TAB_StandardBotAI(bs, thinktime);
		break;

	case BOT_HYBRID:
		HYBRID_StandardBotAI(bs, thinktime);
		break;

	case BOT_AOTC:
		AOTC_StandardBotAI(bs, thinktime);
		break;

	default: // BOT_STANDARD, BOT_FAST or unknown
		StandardBotAI(bs, thinktime);
		break;
	}

#ifdef _DEBUG
	end = trap_Milliseconds();

	trap_Cvar_Update(&bot_debugmessages);

	if (bot_debugmessages.integer)
	{
		Com_Printf("Single AI frametime: %i\n", (end - start));
	}
#endif

	// Subtract the delta angles again
	for (j = 0; j < 3; j++) {
		bs->viewangles[j] = AngleMod(bs->viewangles[j] - SHORT2ANGLE(bs->cur_ps.delta_angles[j]));
	}

	// Everything was ok
	return qtrue;
}


/*
==================
BotScheduleBotThink
==================
*/
void BotScheduleBotThink(void) {
	int i, botnum;
	int activeBots;
	int thinkMsec;

	activeBots = BotAI_GetActiveBotCount();
	if (activeBots <= 0)
	{
		return;
	}

	thinkMsec = BotAI_GetEffectiveThinkMsec();
	botnum = 0;

	for( i = 0; i < MAX_CLIENTS; i++ ) {
		if( !botstates[i] || !botstates[i]->inuse ) {
			continue;
		}
		/* Spread the expensive AI calls evenly across server frames.  Use the
		 * actual active state count instead of the bookkeeping counter so a
		 * transient add/remove mismatch cannot bunch all 64 bots together. */
		botstates[i]->botthink_residual = thinkMsec * botnum / activeBots;
		botnum++;
	}
}

int PlayersInGame(void)
{
	int i = 0;
	gentity_t *ent;
	int pl = 0;

	while (i < MAX_CLIENTS)
	{
		ent = &g_entities[i];

		if (ent && ent->client && ent->client->pers.connected == CON_CONNECTED)
		{
			pl++;
		}

		i++;
	}

	return pl;
}

/*
==============
BotAISetupClient
==============
*/
int BotAISetupClient(int client, struct bot_settings_s *settings, qboolean restart) {
	bot_state_t *bs;

	// Guard against invalid indices before touching botstates[].
	/*
	 * Static analysis (C6385): make the bounds check obvious for the analyzer
	 * before any botstates[c] access.
	 */
	if ( client < 0 || client >= MAX_CLIENTS ) {
		BotAI_Print(PRT_FATAL, "BotAISetupClient: invalid client index %d\n", client);
		return qfalse;
	}
#ifdef _MSC_VER
	__analysis_assume( client >= 0 && client < MAX_CLIENTS );
#endif
	const int c = client;

	if (!botstates[c]) {
		botstates[c] = (bot_state_t*)B_Alloc(sizeof(bot_state_t));
		if (!botstates[c]) {
			BotAI_Print(PRT_FATAL, "BotAISetupClient: Failed to allocate bot state for client %d\n", client);
			return qfalse;  // Return failure
		}
	}

	G_AIOrdnanceReset(&g_entities[c]);
	memset(botstates[c], 0, sizeof(bot_state_t));

	// Reset per-client style/threat throttles (global arrays).
	if (client >= 0 && client < MAX_CLIENTS)
	{
		botForceCoverUntil[c] = 0;
		botObjectiveEntityPlusOne[c] = 0;
		botObjectiveWaypoint[c] = NULL;
		botItemCoverUntil[c] = 0;
		botLastHurtTime[c] = 0;
		botStylePersonalityInit[c] = qfalse;
		botCoverUntil[c] = 0;
		botCoverWpIndex[c] = -1;
		botPeekUntil[c] = botPeekState[c] = 0;
		botCliffJumpUntil[c] = 0;
        // Per-instance flight windows must not survive bot-slot/map reuse.
        botJetpackFlyUntil[c] = botJetpackRetryUntil[c] = botNextJetpackJump[c] = 0;
        BotStopGrappleAI(c);
        botGrappleStartTime[c] = botNextGrappleDecision[c] = botNextGrappleGapDecision[c] = 0;
        botGrappleUseCooldownUntil[c] = botGrappleRetryUntil[c] = 0;
		memset(&botLiftDetours[c], 0, sizeof(botLiftDetours[c]));
		memset(&botWaypointPassProbes[c], 0, sizeof(botWaypointPassProbes[c]));
		memset(&botGroundEntryProbes[c], 0, sizeof(botGroundEntryProbes[c]));
		memset(&botRouteProgress[c], 0, sizeof(botRouteProgress[c]));
		botR66DangerScanNext[c] = 0;
		botR66DangerEntityPlusOne[c] = 0;
		botR69CongestionScanNext[c] = 0;
		botR69NearestMatePlusOne[c] = 0;
		botR71CombatMatePlusOne[c] = 0;
		botR72SecondCombatMatePlusOne[c] = 0;
		botR72CombatMateCount[c] = 0;
	}


		/*
		 * MSVC static analysis (C6385) can still complain here even though we've
		 * proven 'c' is within [0, MAX_CLIENTS) above. Suppress the false positive
		 * for this specific, validated access.
		 */
	#ifdef _MSC_VER
	#pragma warning(suppress:6385)
	#endif
		bs = botstates[c];

	// Ensure settings are valid before copying
	if (settings == NULL) {
		BotAI_Print(PRT_FATAL, "BotAISetupClient: Invalid bot settings for client %d\n", client);
		return qfalse;
	}

	memcpy(&bs->settings, settings, sizeof(bot_settings_t));

	bs->client = client; //need to know the client number before doing personality stuff

	//initialize bot-file weight defaults. Missing bot-file entries should remain unavailable.
	bs->botWeaponWeights[WP_NONE] = 0;
	bs->botWeaponWeights[WP_MELEE] = 0;									
	bs->botWeaponWeights[WP_STUN_BATON] = 0;
	bs->botWeaponWeights[WP_SABER] = 0;
	bs->botWeaponWeights[WP_BRYAR_PISTOL] = 0;
	bs->botWeaponWeights[WP_BLASTER] = 0;
	bs->botWeaponWeights[WP_DISRUPTOR] = 0;
	bs->botWeaponWeights[WP_BOWCASTER] = 0;
	bs->botWeaponWeights[WP_REPEATER] = 0;
	bs->botWeaponWeights[WP_DEMP2] = 0;
	bs->botWeaponWeights[WP_FLECHETTE] = 0;
	bs->botWeaponWeights[WP_ROCKET_LAUNCHER] = 0;
	bs->botWeaponWeights[WP_CONCUSSION] = 0;
	bs->botWeaponWeights[WP_THERMAL] = 0;
	bs->botWeaponWeights[WP_TRIP_MINE] = 0;
	bs->botWeaponWeights[WP_DET_PACK] = 0;
	bs->botWeaponWeights[WP_BRYAR_OLD] = 0;
	
	bs->botItemWeights[HI_NONE] = 0;
	bs->botItemWeights[HI_SEEKER] = 0;
	bs->botItemWeights[HI_SHIELD] = 0;
	bs->botItemWeights[HI_MEDPAC] = 0;
	bs->botItemWeights[HI_SHIELDBOOSTER] = 0;
	bs->botItemWeights[HI_BINOCULARS] = 0;
	bs->botItemWeights[HI_SENTRY_GUN] = 0;
	bs->botItemWeights[HI_JETPACK] = 0;	
	bs->botItemWeights[HI_SQUADTEAM] = 0;	
	bs->botItemWeights[HI_VEHICLEMOUNT] = 0;		
	bs->botItemWeights[HI_EWEB] = 0;			
	bs->botItemWeights[HI_CLOAK] = 0;
	bs->botItemWeights[HI_FLAMETHROWER] = 0;
	bs->botItemWeights[HI_ELECTROSHOCKER] = 0;	
	bs->botItemWeights[HI_SPHERESHIELD] = 0;
	bs->botItemWeights[HI_OVERLOAD] = 0;
	bs->botItemWeights[HI_GRAPPLE] = 0;

	bs->botForceTypeWeights[FT_NONE] = 0;
	bs->botForceTypeWeights[FT_PUSHA] = 0;
	bs->botForceTypeWeights[FT_PULLA] = 0;	
	bs->botForceTypeWeights[FT_HEALA] = 0;	
	bs->botForceTypeWeights[FT_PROTECTA] = 0;	
	bs->botForceTypeWeights[FT_ABSORBA] = 0;
	bs->botForceTypeWeights[FT_TELEPATHYA] = 0;
	bs->botForceTypeWeights[FT_STASISA] = 0;
	bs->botForceTypeWeights[FT_GRIPA] = 0;
	bs->botForceTypeWeights[FT_LIGHTNINGA] = 0;
	bs->botForceTypeWeights[FT_DRAINA] = 0;
	bs->botForceTypeWeights[FT_RAGEA] = 0;
	bs->botForceTypeWeights[FT_DESTRUCTIONA] = 0;
	
	bs->botWeaponTypeWeights[WT_NONE] = 0;
	bs->botWeaponTypeWeights[WT_WRISTA] = 0;
	bs->botWeaponTypeWeights[WT_WRISTB] = 0;
	bs->botWeaponTypeWeights[WT_PISTOLA] = 0;
	bs->botWeaponTypeWeights[WT_PISTOLB] = 0;
	bs->botWeaponTypeWeights[WT_BLASTERA] = 0;
	bs->botWeaponTypeWeights[WT_BLASTERB] = 0;	
	bs->botWeaponTypeWeights[WT_DISRUPTORA] = 0;
	bs->botWeaponTypeWeights[WT_DISRUPTORB] = 0;		
	bs->botWeaponTypeWeights[WT_BOWCASTERA] = 0;
	bs->botWeaponTypeWeights[WT_BOWCASTERB] = 0;	
	bs->botWeaponTypeWeights[WT_REPEATERA] = 0;
	bs->botWeaponTypeWeights[WT_REPEATERB] = 0;		
	bs->botWeaponTypeWeights[WT_DEMP2A] = 0;
	bs->botWeaponTypeWeights[WT_DEMP2B] = 0;		
	bs->botWeaponTypeWeights[WT_FLECHETTEA] = 0;
	bs->botWeaponTypeWeights[WT_FLECHETTEB] = 0;	
	bs->botWeaponTypeWeights[WT_CONCUSSIONA] = 0;
	bs->botWeaponTypeWeights[WT_CONCUSSIONB] = 0;	
	bs->botWeaponTypeWeights[WT_ROCKETA] = 0;
	bs->botWeaponTypeWeights[WT_ROCKETB] = 0;	
	bs->botWeaponTypeWeights[WT_THERMALA] = 0;
	bs->botWeaponTypeWeights[WT_THERMALB] = 0;
	bs->botWeaponTypeWeights[WT_TRIPMINEA] = 0;
	bs->botWeaponTypeWeights[WT_TRIPMINEB] = 0;
	bs->botWeaponTypeWeights[WT_DETPACKA] = 0;
	bs->botWeaponTypeWeights[WT_DETPACKB] = 0;
	bs->botWeaponTypeWeights[WT_OLDA] = 0;
	bs->botWeaponTypeWeights[WT_OLDB] = 0;
	
	
	

	bs->botItemTypeWeights[HT_NONE] = 0;
	bs->botItemTypeWeights[HT_FLAMETHROWERA] = 0;
	bs->botItemTypeWeights[HT_ELECTROSHOCKERA] = 0;
	bs->botItemTypeWeights[HT_JETPACKA] = 0;
	bs->botItemTypeWeights[HT_JETPACKB] = 0;
	bs->botItemTypeWeights[HT_JETPACKC] = 0;
	bs->botItemTypeWeights[HT_JETPACKD] = 0;
	bs->botItemTypeWeights[HT_JETPACKE] = 0;
	bs->botItemTypeWeights[HT_JETPACKF] = 0;
	bs->botItemTypeWeights[HT_SQUADTEAMA] = 0;
	bs->botItemTypeWeights[HT_SQUADTEAMB] = 0;
	bs->botItemTypeWeights[HT_SQUADTEAMC] = 0;
	bs->botItemTypeWeights[HT_SQUADTEAMD] = 0;
	bs->botItemTypeWeights[HT_SQUADTEAME] = 0;
	bs->botItemTypeWeights[HT_SQUADTEAMF] = 0;
	bs->botItemTypeWeights[HT_SQUADTEAMG] = 0;
	bs->botItemTypeWeights[HT_SQUADTEAMH] = 0;
	bs->botItemTypeWeights[HT_SQUADTEAMI] = 0;
	bs->botItemTypeWeights[HT_SQUADTEAMJ] = 0;
	bs->botItemTypeWeights[HT_SQUADTEAMK] = 0;
	bs->botItemTypeWeights[HT_SQUADTEAML] = 0;
	//[BotTweaks] UNIQUEFIXME - wha?
//	bs->botWeaponWeights[WP_TRIP_MINE] = 3;
//	bs->botWeaponWeights[WP_TRIP_MINE] = 10;
	//[/BotTweaks]UNIQUEFIXME - wha?
//	bs->botWeaponWeights[WP_DET_PACK] = 0;
//	bs->botWeaponWeights[WP_MELEE] = 1;
//	bs->botWeaponWeights[WP_BRYAR_OLD] = 10; 
	//[NewWeapons][EnhancedImpliment]
	/*
	bs->botWeaponWeights[WP_BRYAR_OLD] = 1;
	bs->botWeaponWeights[WP_ZAM_BLASTER] = 2;
	bs->botWeaponWeights[WP_NABOO_BLASTER] = 2;
	bs->botWeaponWeights[WP_NONE2] = 0;
	bs->botWeaponWeights[WP_FLAMETHROWER] = 17;
	bs->botWeaponWeights[WP_FREE2] = 0;
	bs->botWeaponWeights[WP_FREE3] = 0;
	bs->botWeaponWeights[WP_FREE4] = 0;
	bs->botWeaponWeights[WP_FREE5] = 0;
	bs->botWeaponWeights[WP_FREE6] = 0;
	bs->botWeaponWeights[WP_FREE7] = 0;
	bs->botWeaponWeights[WP_FREE8] = 0;
	bs->botWeaponWeights[WP_DKA_ARM] = 0;
	bs->botWeaponWeights[WP_SBD_ARM] = 20;
	bs->botWeaponWeights[WP_ADV_DISRUPTOR] = 14;
	bs->botWeaponWeights[WP_ADV_ROCKET] = 19;
	bs->botWeaponWeights[WP_GRAPPLE_HOOK] = 0;
	bs->botWeaponWeights[WP_TRIP_MINE_2] = 5;
	bs->botWeaponWeights[WP_NONE3] = 0;
	bs->botWeaponWeights[WP_WESTAR] = 3;
	bs->botWeaponWeights[WP_FETT_BLASTER] = 4;
	bs->botWeaponWeights[WP_ZAM_RIFLE] = 7;
	bs->botWeaponWeights[WP_TUSKEN_RIFLE] = 7;
	bs->botWeaponWeights[WP_CLONE_LIGHT_RIFLE] = 7;
	bs->botWeaponWeights[WP_SEP_ROCKET] = 19;
	bs->botWeaponWeights[WP_MP_BLASTER] = 8;
	bs->botWeaponWeights[WP_OFFICER_PISTOL] = 9;
	bs->botWeaponWeights[WP_NABOO_S5] = 8;
	bs->botWeaponWeights[WP_CLONE_BLASTER] = 8;
	bs->botWeaponWeights[WP_DROID_BLASTER] = 8;
	bs->botWeaponWeights[WP_TUSKEN_RIFLE2] = 8;
	bs->botWeaponWeights[WP_NABOO_SEC_PISTOL] = 7;
	bs->botWeaponWeights[WP_SITH_SCEPTER] = 20;
	bs->botWeaponWeights[WP_NONE4] = 0;
	bs->botWeaponWeights[WP_VIBROBLADE2] = 13; // For enhancing lightsaber... But if we need more weapons, these can be used! - uq1
	bs->botWeaponWeights[WP_FORCE_PIKE] = 11; // For enhancing lightsaber...
	bs->botWeaponWeights[WP_AMPHI_STAFF] = 12; // For enhancing lightsaber...
	bs->botWeaponWeights[WP_VIBROAXE2] = 11; // For enhancing lightsaber...
	bs->botWeaponWeights[WP_SABER6] = 0; // For enhancing lightsaber...
	bs->botWeaponWeights[WP_VIBROAXE] = 10;
	bs->botWeaponWeights[WP_VIBRODAGGER] = 9;
	bs->botWeaponWeights[WP_VIBROBLADE] = 10;
	bs->botWeaponWeights[WP_SITH_SWORD] = 14;
	bs->botWeaponWeights[WP_STAFF1] = 15;
	bs->botWeaponWeights[WP_TUSKEN_STAFF] = 11;
	bs->botWeaponWeights[WP_NOGHRI_STICK] = 10;

//	WP_EMPLACED_GUN, // Always at the end...
//	WP_TURRET, // Always at the end...
	*/
	//[/NewWeapons]

	BotUtilizePersonality(bs);

	if (g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL)
	{
		bs->botWeaponWeights[WP_SABER] = 13;
	}

	//allocate a goal state
	bs->gs = trap_BotAllocGoalState(client);

	//allocate a weapon state
	bs->ws = trap_BotAllocWeaponState();

	bs->inuse = qtrue;
	bs->entitynum = client;
	bs->setupcount = 4;
	bs->entergame_time = FloatTime();
	bs->ms = trap_BotAllocMoveState();
	numbots++;

	//NOTE: reschedule the bot thinking
	BotScheduleBotThink();

	if (PlayersInGame())
	{ //don't talk to yourself
		BotDoChat(bs, "GeneralGreetings", 0);
	}

	return qtrue;
}

/*
==============
BotAIShutdownClient
==============
*/
int BotAIShutdownClient(int client, qboolean restart) {
	// Guard against invalid indices before touching botstates[].
	if (client < 0 || client >= MAX_CLIENTS) {
		return qfalse;
	}

	G_AIOrdnanceReset(&g_entities[client]);

	// Reset per-client style/threat throttles (global arrays).
	{
		botForceCoverUntil[client] = 0;
		botObjectiveEntityPlusOne[client] = 0;
		botObjectiveWaypoint[client] = NULL;
		botItemCoverUntil[client] = 0;
		botLastHurtTime[client] = 0;
		botCliffJumpUntil[client] = 0;
		memset(&botLiftDetours[client], 0, sizeof(botLiftDetours[client]));
		memset(&botWaypointPassProbes[client], 0, sizeof(botWaypointPassProbes[client]));
		memset(&botGroundEntryProbes[client], 0, sizeof(botGroundEntryProbes[client]));
		memset(&botRouteProgress[client], 0, sizeof(botRouteProgress[client]));
		botR66DangerScanNext[client] = 0;
		botR66DangerEntityPlusOne[client] = 0;
		botR69CongestionScanNext[client] = 0;
		botR69NearestMatePlusOne[client] = 0;
		botR71CombatMatePlusOne[client] = 0;
		botR72SecondCombatMatePlusOne[client] = 0;
		botR72CombatMateCount[client] = 0;
	}

	bot_state_t *bs;

	bs = BotAI_GetState(client);
	if (!bs || !bs->inuse) {
		//BotAI_Print(PRT_ERROR, "BotAIShutdownClient: client %d already shutdown\n", client);
		return qfalse;
	}

	trap_BotFreeMoveState(bs->ms);
	//free the goal state`			
	trap_BotFreeGoalState(bs->gs);
	//free the weapon weights
	trap_BotFreeWeaponState(bs->ws);
	//
	//clear the bot state
	memset(bs, 0, sizeof(bot_state_t));
	//set the inuse flag to qfalse
	bs->inuse = qfalse;
	//there's one bot less
	numbots--;
	//everything went ok
	return qtrue;
}

/*
==============
BotResetState

called when a bot enters the intermission or observer mode and
when the level is changed
==============
*/
void BotResetState(bot_state_t *bs) {
	int client, entitynum, inuse;
	int movestate, goalstate, weaponstate;
	bot_settings_t settings;
	playerState_t ps;							//current player state
	float entergame_time;

	//save some things that should not be reset here
	memcpy(&settings, &bs->settings, sizeof(bot_settings_t));
	memcpy(&ps, &bs->cur_ps, sizeof(playerState_t));
	inuse = bs->inuse;
	client = bs->client;
	entitynum = bs->entitynum;
	movestate = bs->ms;
	goalstate = bs->gs;
	weaponstate = bs->ws;
	entergame_time = bs->entergame_time;
	//reset the whole state
    if (client >= 0 && client < MAX_CLIENTS) {
        G_AIOrdnanceReset(&g_entities[client]);
        memset(&botGroundEntryProbes[client], 0, sizeof(botGroundEntryProbes[client]));
        memset(&botRouteProgress[client], 0, sizeof(botRouteProgress[client]));
        // Per-instance flight windows must not survive bot-slot/map reuse.
        botJetpackFlyUntil[client] = botJetpackRetryUntil[client] = botNextJetpackJump[client] = 0;
        BotStopGrappleAI(client);
        botGrappleStartTime[client] = botNextGrappleDecision[client] = botNextGrappleGapDecision[client] = 0;
        botGrappleUseCooldownUntil[client] = botGrappleRetryUntil[client] = 0;
    }
	memset(bs, 0, sizeof(bot_state_t));
	//copy back some state stuff that should not be reset
	bs->ms = movestate;
	bs->gs = goalstate;
	bs->ws = weaponstate;
	memcpy(&bs->cur_ps, &ps, sizeof(playerState_t));
	memcpy(&bs->settings, &settings, sizeof(bot_settings_t));
	bs->inuse = inuse;
	bs->client = client;
	bs->entitynum = entitynum;
	bs->entergame_time = entergame_time;
	//reset several states
	if (bs->ms) trap_BotResetMoveState(bs->ms);
	if (bs->gs) trap_BotResetGoalState(bs->gs);
	if (bs->ws) trap_BotResetWeaponState(bs->ws);
	if (bs->gs) trap_BotResetAvoidGoals(bs->gs);
	if (bs->ms) trap_BotResetAvoidReach(bs->ms);

}

/*
==============
BotAILoadMap
==============
*/
int BotAILoadMap( int restart ) {
	int			i;

	/* Map-local bot route data must behave exactly like a fresh DLL load. */
	BotWaypoint_ResetMapState();
	BotResetObjectiveCaches();
	flagRed = NULL;
	oFlagRed = NULL;
	flagBlue = NULL;
	oFlagBlue = NULL;
	eFlagRed = NULL;
	droppedRedFlag = NULL;
	eFlagBlue = NULL;
	droppedBlueFlag = NULL;

	/* Client entity numbers may still be zero during map setup. Reset the
	 * complete map-local planner independently of client-slot construction. */
	G_AIOrdnanceReset(NULL);
	for (i = 0; i < MAX_CLIENTS; i++) {
		botNextEnemyScanTime[i] = 0;
		botLastHurtTime[i] = 0;
		botCliffJumpUntil[i] = 0;
		memset(&botLiftDetours[i], 0, sizeof(botLiftDetours[i]));
		memset(&botWaypointPassProbes[i], 0, sizeof(botWaypointPassProbes[i]));
		memset(&botGroundEntryProbes[i], 0, sizeof(botGroundEntryProbes[i]));
		memset(&botRouteProgress[i], 0, sizeof(botRouteProgress[i]));
		botR66DangerScanNext[i] = 0;
		botR66DangerEntityPlusOne[i] = 0;
		botR69CongestionScanNext[i] = 0;
		botR69NearestMatePlusOne[i] = 0;
		botR71CombatMatePlusOne[i] = 0;
		botR72SecondCombatMatePlusOne[i] = 0;
		botR72CombatMateCount[i] = 0;
		if (botstates[i] && botstates[i]->inuse) {
			BotResetState( botstates[i] );
			botstates[i]->setupcount = 4;
		}
	}

	return qtrue;
}

//rww - bot ai

//standard visibility check
int OrgVisible(vec3_t org1, vec3_t org2, int ignore)
{
	trace_t tr;

	trap_Trace(&tr, org1, NULL, NULL, org2, ignore, MASK_SOLID);

	if (tr.fraction == 1)
	{
		return 1;
	}

	return 0;
}

//special waypoint visibility check
//RACC
//0 = wall in way
//1 = player or no obstruction
//2 = force field in the way.
int WPOrgVisible(gentity_t *bot, vec3_t org1, vec3_t org2, int ignore)
{
	trace_t tr;
	gentity_t *ownent;

	trap_Trace(&tr, org1, NULL, NULL, org2, ignore, MASK_SOLID);

	if (tr.fraction == 1)
	{
		trap_Trace(&tr, org1, NULL, NULL, org2, ignore, MASK_PLAYERSOLID);

		if (tr.fraction != 1 && tr.entityNum != ENTITYNUM_NONE && g_entities[tr.entityNum].s.eType == ET_SPECIAL)
		{
			if (g_entities[tr.entityNum].parent && g_entities[tr.entityNum].parent->client)
			{
				ownent = g_entities[tr.entityNum].parent;

				if (OnSameTeam(bot, ownent) || bot->s.number == ownent->s.number)
				{
					return 1;
				}
			}
			return 2;
		}

		return 1;
	}

	return 0;
}

//visibility check with hull trace
int OrgVisibleBox(vec3_t org1, vec3_t mins, vec3_t maxs, vec3_t org2, int ignore)
{
	trace_t tr;

	if (g_RMG.integer)
	{
		trap_Trace(&tr, org1, NULL, NULL, org2, ignore, MASK_SOLID);
	}
	else
	{
		trap_Trace(&tr, org1, mins, maxs, org2, ignore, MASK_SOLID);
	}

	if (tr.fraction == 1 && !tr.startsolid && !tr.allsolid)
	{
		return 1;
	}

	return 0;
}

static qboolean BotDetourFromLift(bot_state_t *bs);
static qboolean BotWaitForPlatform(bot_state_t *bs);
static qboolean BotTrafficApproachReachable(bot_state_t *bs, const wpobject_t *wp);

static qboolean BotLiftWaypointBlocked(int client, int index)
{
	return client >= 0 && client < MAX_CLIENTS &&
		index >= 0 && index < MAX_WPARRAY_SIZE &&
		botLiftDetours[client].avoidUntil > level.time &&
		(botLiftDetours[client].avoidMask[index >> 5] & (1U << (index & 31))) != 0;
}

static qboolean BotLiftTrailBlocked(const bot_state_t *bs, int first, int last)
{
	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS ||
		botLiftDetours[bs->client].avoidUntil <= level.time)
		return qfalse;
	for (int word = first >> 5; word <= (last >> 5); ++word) {
		unsigned int mask = botLiftDetours[bs->client].avoidMask[word];
		if (word == (first >> 5)) mask &= ~0U << (first & 31);
		if (word == (last >> 5)) mask &= ~0U >> (31 - (last & 31));
		if (mask) return qtrue;
	}
	return qfalse;
}

static qboolean BotLiftRouteActive(const bot_state_t *bs)
{
	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS || !bs->wpCurrent)
		return qfalse;
	const botLiftDetour_t *route = &botLiftDetours[bs->client];
	return route->routeCount > 0 && route->routeCount <= MAX_WPARRAY_SIZE &&
		route->routeCursor >= 0 && route->routeCursor < route->routeCount &&
		(bs->wpDestination ? route->routeGoal == bs->wpDestination->index :
		 route->trafficDetour && route->localContinuation) &&
		bs->botRoute[route->routeCursor] == bs->wpCurrent->index;
}

static void BotReleaseLiftCommand(bot_state_t *bs)
{
	bs->liftWaitWaypoint = NULL;
	bs->liftWaitUntil = 0;
	VectorClear(bs->liftWaitDir);
}

static void BotClearLiftWait(bot_state_t *bs)
{
	BotReleaseLiftCommand(bs);
	bs->liftDetourTime = 0;
	botLiftDetours[bs->client].waitDeadline = 0;
	botLiftDetours[bs->client].waitMoverPlusOne = 0;
	botLiftDetours[bs->client].waitWaypointPlusOne = 0;
	botLiftDetours[bs->client].retryAt = 0;
	botLiftDetours[bs->client].clearanceUntil = 0;
}

static qboolean BotLiftIsVerticalMover(const gentity_t *mover)
{
	return G_AIVerticalLift(mover);
}

static qboolean BotLiftColumnContains(const gentity_t *mover, const vec3_t point)
{
	if (point[0] < mover->r.absmin[0] - 8 || point[0] > mover->r.absmax[0] + 8 ||
		point[1] < mover->r.absmin[1] - 8 || point[1] > mover->r.absmax[1] + 8)
		return qfalse;
	float low = fminf(mover->pos1[2], fminf(mover->pos2[2], mover->r.currentOrigin[2]));
	float high = fmaxf(mover->pos1[2], fmaxf(mover->pos2[2], mover->r.currentOrigin[2]));
	if (!Q_stricmp(mover->classname, "func_train")) {
		const gentity_t *first = mover->nextTrain, *stop = first;
		for (int i = 0; stop && i < 64; ++i) {
			low = fminf(low, stop->s.origin[2]);
			high = fmaxf(high, stop->s.origin[2]);
			stop = stop->nextTrain;
			if (stop == first) break;
		}
	}
	return point[2] >= low + mover->r.maxs[2] - 48 &&
		point[2] <= high + mover->r.maxs[2] + 96;
}

/* R191: final crowd/cliff processing may legitimately zero a bot's input
 * before the shared lift controller sees it. The live route still carries
 * its intent to board. Read that intent without changing the route, using
 * the current waypoint only; a distant strategic goal or looking at a car
 * does not authorize boarding. Physical availability remains ai_util's job. */
qboolean BotTrafficWantsLift(int clientNum, const gentity_t *mover)
{
	const bot_state_t *bs;
	const gentity_t *self;
	const wpobject_t *wp;
	if (clientNum < 0 || clientNum >= MAX_CLIENTS ||
		gDeactivated || gBotEdit || bot_forgimmick.integer ||
		!BotLiftIsVerticalMover(mover))
		return qfalse;
	bs = BotAI_GetState(clientNum);
	self = &g_entities[clientNum];
	if (!bs || !bs->inuse || !self->inuse || !self->client || self->NPC ||
		!(self->r.svFlags & SVF_BOT) || self->health <= 0 ||
		self->client->ps.pm_type != PM_NORMAL ||
		self->client->sess.sessionTeam == TEAM_SPECTATOR ||
		bs->wpCamping || bs->forceMove_Forward || bs->forceMove_Right ||
		bs->forceMove_Up || BotJetpackOwnsMovement(bs) ||
		BotForceTraversalActive(bs) || BotGrappleTraversalActive(bs))
		return qfalse;
	wp = bs->wpCurrent;
	if (!wp || !wp->inuse || wp->index < 0 || wp->index >= gWPNum ||
		wp->index >= MAX_WPARRAY_SIZE || gWPArray[wp->index] != wp ||
		wp->forceJumpTo || (wp->flags & WPFLAG_JUMP) ||
		BotLiftWaypointBlocked(clientNum, wp->index))
		return qfalse;
	/* An explicit stationary order keeps ownership. An actual authored lift
 	 * wait is allowed to be stationary while requesting the arrived car. */
	if (bs->beStill > level.time && bs->liftWaitWaypoint != wp &&
		!(wp->flags & (WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC)))
		return qfalse;
	/* The column helper permits an eight-unit route tolerance. This fallback
 	 * is stricter: adjacent corridor waypoints must not trigger boarding. */
	if (wp->origin[0] < mover->r.absmin[0] || wp->origin[0] > mover->r.absmax[0] ||
		wp->origin[1] < mover->r.absmin[1] || wp->origin[1] > mover->r.absmax[1])
		return qfalse;
	return BotLiftColumnContains(mover, wp->origin);
}

// Unflagged route points still describe real lifts. Cache only the small mover
// inventory, never their changing positions/availability, once per half second.
static int BotLiftMoverAtWaypoint(const wpobject_t *wp)
{
	if (botLiftMoverScanTime < 0 || botLiftMoverScanTime > level.time ||
		level.time - botLiftMoverScanTime >= 500 || botLiftMoverMapStart != level.startTime) {
		botLiftMoverCount = 0;
		for (int i = level.maxclients; i < level.num_entities && i < ENTITYNUM_WORLD; ++i)
			if (BotLiftIsVerticalMover(&g_entities[i]))
				botLiftMovers[botLiftMoverCount++] = i;
		botLiftMoverScanTime = level.time;
		botLiftMoverMapStart = level.startTime;
	}
	for (int i = 0; i < botLiftMoverCount; ++i) {
		const int number = botLiftMovers[i];
		if (BotLiftIsVerticalMover(&g_entities[number]) &&
			BotLiftColumnContains(&g_entities[number], wp->origin))
			return number;
	}
	return ENTITYNUM_NONE;
}

// Every passenger need not stand on the same centre point. A real support
// contact on the authored car at this stop is the completed boarding link.
static qboolean BotLiftWaypointReached(const bot_state_t *bs)
{
	const gentity_t *self = &g_entities[bs->client];
	const int ground = self->client->ps.groundEntityNum;
	return bs->wpCurrent && ground >= 0 && ground < ENTITYNUM_WORLD &&
		BotLiftIsVerticalMover(&g_entities[ground]) &&
		BotLiftColumnContains(&g_entities[ground], bs->wpCurrent->origin) &&
		fabsf(bs->wpCurrent->origin[2] - self->client->ps.origin[2]) <= STEPSIZE * 2;
}

static qboolean BotLiftCommandPath(const bot_state_t *bs, const vec3_t direction, float distance)
{
	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS ||
		botLiftCommandTime[bs->client] != level.time || !(distance > 0 && distance <= 192))
		return qfalse;
	gentity_t *self = &g_entities[bs->client];
	const int mover = botLiftCommandMover[bs->client];
	if (mover < 0 || mover >= ENTITYNUM_WORLD || !BotLiftIsVerticalMover(&g_entities[mover]) ||
		DistanceSquared(self->client->ps.origin, botLiftCommandOrigin[bs->client]) > .01f ||
		DotProduct(direction, botLiftCommandDirection[bs->client]) < .99f)
		return qfalse;
	vec3_t above, below, target;
	trace_t support;
	VectorMA(self->client->ps.origin, distance, direction, above);
	VectorCopy(above, below);
	above[2] += STEPSIZE + .5f;
	below[2] -= STEPSIZE * 2;
	trap_Trace(&support, above, self->r.mins, self->r.maxs, below, bs->client,
		self->clipmask | MASK_SOLID | CONTENTS_BODY | CONTENTS_BOTCLIP | CONTENTS_LAVA | CONTENTS_SLIME);
	if (support.startsolid || support.allsolid || support.fraction >= 1 ||
		support.plane.normal[2] < .7f)
		return qfalse;
	VectorCopy(support.endpos, target);
	target[2] += .125f;
	return G_AILiftPathClear(self, target);
}

// Riders need to pass one another too. Accept a short side-step only after
// proving both legs to the landing, and retain that corner until it is reached
// instead of choosing a different side on every AI input.
static qboolean BotLiftExitLane(bot_state_t *bs, gentity_t *car, const vec3_t exit, vec3_t target)
{
	gentity_t *self = &g_entities[bs->client];
	const playerState_t *ps = &self->client->ps;
	botLiftExitLane_t *lane = &botLiftExitLanes[bs->client];
	if (lane->until > level.time && lane->mapStart == level.startTime &&
		lane->mover == car->s.number && lane->waypoint == bs->wpCurrent->index &&
		lane->spawnCount == ps->persistant[PERS_SPAWN_COUNT]) {
		lane->corner[2] = ps->origin[2];
		const float dx = lane->corner[0] - ps->origin[0];
		const float dy = lane->corner[1] - ps->origin[1];
		if (dx * dx + dy * dy > 6 * 6 && G_AILiftPathClear(self, lane->corner) &&
			G_AILiftPathClearAt(self, lane->corner, lane->exit)) {
			VectorCopy(lane->corner, target);
			return qtrue;
		}
		if (G_AILiftPathClear(self, lane->exit)) {
			VectorCopy(lane->exit, target);
			return qtrue;
		}
	}
	lane->until = 0;
	const int major = fabsf(exit[0] - ps->origin[0]) >= fabsf(exit[1] - ps->origin[1]) ? 0 : 1;
	const int side = 1 - major;
	const float low = car->r.absmin[side] - self->r.mins[side] + 8;
	const float high = car->r.absmax[side] - self->r.maxs[side] - 8;
	const float clearance = self->r.maxs[side] - self->r.mins[side] + 12;
	if (low > high) return qfalse;
	for (int attempt = 0; attempt < 4; ++attempt) {
		vec3_t corner, landing;
		VectorCopy(ps->origin, corner);
		const qboolean positive = ((bs->client & 1) ^ (attempt & 1)) != 0;
		corner[side] = attempt < 2 ?
			Com_Clamp(low, high, ps->origin[side] + (positive ? clearance : -clearance)) :
			positive ? high : low;
		if (fabsf(corner[side] - ps->origin[side]) < 8) continue;
		VectorCopy(exit, landing);
		landing[side] = corner[side];
		if (!G_AILiftPathClear(self, corner) || !G_AILiftPathClearAt(self, corner, landing))
			continue;
		lane->until = level.time + 2000;
		lane->mover = car->s.number;
		lane->waypoint = bs->wpCurrent->index;
		lane->spawnCount = ps->persistant[PERS_SPAWN_COUNT];
		lane->mapStart = level.startTime;
		VectorCopy(corner, lane->corner);
		VectorCopy(landing, lane->exit);
		VectorCopy(corner, target);
		return qtrue;
	}
	return qfalse;
}

// An arrived car requires a positive boarding command. The ordinary route's
// destination may be at the opposite stop, and its full-speed lookahead may
// extend past a small deck. Own only this short, live checked connection;
// attacks/aim, authored destinations and traversal abilities keep their owners.
static qboolean BotApplyLiftMovement(bot_state_t *bs, bot_input_t *bi)
{
	if (!bs || !bi || !bs->wpCurrent || bs->client < 0 || bs->client >= MAX_CLIENTS ||
		gDeactivated || gBotEdit || bot_forgimmick.integer || bs->wpCamping ||
		bs->forceMove_Forward || bs->forceMove_Right || bs->forceMove_Up ||
		BotJetpackOwnsMovement(bs) || BotForceTraversalActive(bs) || BotGrappleTraversalActive(bs))
		return qfalse;
	gentity_t *self = &g_entities[bs->client];
	playerState_t *ps = &self->client->ps;
	if (!self->inuse || self->health <= 0 || ps->pm_type != PM_NORMAL ||
		ps->groundEntityNum == ENTITYNUM_NONE || ps->gravity <= 0 ||
		self->client->sess.sessionTeam == TEAM_SPECTATOR || self->m_pVehicle || ps->m_iVehicleNum ||
		self->client->noclip || self->waterlevel > 1 || (ps->userInt1 & LOCK_ALL_MASK) ||
		(ps->pm_flags & (PMF_STUCK_TO_WALL | PMF_GRAPPLE_PULL | PMF_TIME_KNOCKBACK)) ||
		ps->forceHandExtend != HANDEXTEND_NONE || ps->saberLockTime > level.time ||
		PM_InKnockDown(ps) || BG_InRoll(ps, ps->legsAnim) || ps->forceGripChangeMovetype ||
		ps->emplacedIndex || (ps->legsAnim >= BOTH_PAIN1 && ps->legsAnim <= BOTH_PAIN18 && ps->legsTimer > 0) ||
		(ps->eFlags2 & (EF2_FLYING | EF2_HELD_BY_MONSTER)) || ps->heldByClient ||
		(self->r.svFlags & SVF_ICARUS_FREEZE) || self->next_roff_time > level.time)
		return qfalse;
	const int ground = ps->groundEntityNum;
	const qboolean riding = ground >= 0 && ground < ENTITYNUM_WORLD &&
		BotLiftIsVerticalMover(&g_entities[ground]);
	const int mover = riding ? ground : BotLiftMoverAtWaypoint(bs->wpCurrent);
	if (mover == ENTITYNUM_NONE || bs->beStill > level.time)
		return qfalse;
	if (!riding && (!G_CrowdWalker(self) || bs->wpCurrent->forceJumpTo ||
		(bs->wpCurrent->flags & WPFLAG_JUMP)))
		return qfalse;
	vec3_t target, direction;
	qboolean moving = qfalse;
	if (!riding) {
		if (!G_AILiftBoardingPoint(self, &g_entities[mover], target))
			return qfalse;
		BotClearLiftWait(bs);
		moving = qtrue;
	} else {
		// Only disembark onto a real landing at this floor. During travel,
		// holding position lets G_RunMover transport the passenger normally.
		VectorCopy(bs->wpCurrent->origin, target);
		if (fabsf(target[2] - ps->origin[2]) <= STEPSIZE) {
			VectorSubtract(target, ps->origin, direction);
			direction[2] = 0;
			const float length = VectorNormalize(direction);
			if (length > 160) {
				VectorMA(ps->origin, 160, direction, target);
				target[2] = bs->wpCurrent->origin[2];
			}
			vec3_t exit;
			VectorCopy(target, exit);
			botLiftExitLane_t *lane = &botLiftExitLanes[bs->client];
			if (lane->until > level.time)
				moving = BotLiftExitLane(bs, &g_entities[mover], exit, target);
			if (!moving) moving = G_AILiftPathClear(self, target);
			if (!moving) {
				// A passenger at the centre must not close every exit lane.
				// Keep the route goal, but retain the passenger's lateral lane
				// until off the car. It still needs live hull/body/landing proof.
				const int major = fabsf(direction[0]) >= fabsf(direction[1]) ? 0 : 1;
				target[1 - major] = ps->origin[1 - major];
				if (DistanceSquared(target, ps->origin) > 4 * 4)
					moving = G_AILiftPathClear(self, target);
			}
			if (!moving) moving = BotLiftExitLane(bs, &g_entities[mover], exit, target);
		}
		// Ground contact begins at the very edge of a deck. Continue to an
		// inset place before waiting, so the complete body clears the sill
		// and reaches the platform's normal touch trigger.
		if (!moving)
			moving = G_AILiftBoardingPoint(self, &g_entities[mover], target);
	}
	bi->actionflags &= ~(ACTION_MOVEFORWARD | ACTION_MOVEBACK | ACTION_MOVELEFT |
		ACTION_MOVERIGHT | ACTION_JUMP | ACTION_DELAYEDJUMP);
	VectorClear(bi->dir);
	bi->speed = 0;
	if (moving) {
		VectorSubtract(target, ps->origin, direction);
		direction[2] = 0;
		const float distance = VectorNormalize(direction);
		if (distance > 3) {
			VectorCopy(direction, bi->dir);
			bi->speed = fminf(180, distance * 10);
			botLiftCommandTime[bs->client] = level.time;
			botLiftCommandMover[bs->client] = mover;
			VectorCopy(ps->origin, botLiftCommandOrigin[bs->client]);
			VectorCopy(direction, botLiftCommandDirection[bs->client]);
		}
	}
	bs->wpTravelTime = level.time + 10000;
	bs->wpSeenTime = level.time + 1500;
	return qtrue;
}

// Waypoint reacquisition or a one-tick combat diversion is still the same visit
// to an entrance. Only physical departure, actual boarding or flight ends it.
static void BotUpdateLiftVisit(bot_state_t *bs)
{
	botLiftDetour_t *route = &botLiftDetours[bs->client];
	const int ground = g_entities[bs->client].client->ps.groundEntityNum;
	vec3_t distance;
	VectorSubtract(bs->origin, route->waitOrigin, distance);
	if (route->waitDeadline && (distance[0] * distance[0] + distance[1] * distance[1] > 192 * 192 ||
		fabsf(distance[2]) > 64 || BotJetpackOwnsMovement(bs) ||
        ((ground == ENTITYNUM_NONE ||
          (g_entities[bs->client].client->ps.pm_flags & PMF_GRAPPLE_PULL)) &&
         (BotForceTraversalActive(bs) || BotGrappleTraversalActive(bs))) ||
        (g_entities[bs->client].client->ps.pm_flags & PMF_STUCK_TO_WALL) ||
		(ground >= 0 && ground < ENTITYNUM_WORLD && g_entities[ground].s.eType == ET_MOVER))) {
		BotClearLiftWait(bs);
	} else if (bs->liftWaitWaypoint && bs->wpCurrent != bs->liftWaitWaypoint) {
		BotReleaseLiftCommand(bs);
	}
	// The entrance's deadline must still run when ordinary navigation has
	// reacquired its approach point, or an earlier AI branch returns before
	// the waypoint routine. The saved point identifies the blocked transition;
	// the current strategic destination remains the graph search's goal.
	const int waiting = route->waitWaypointPlusOne - 1;
	gentity_t *self = &g_entities[bs->client];
	if (route->waitDeadline > 0 && level.time >= route->waitDeadline &&
		route->retryAt <= level.time && waiting >= 0 && waiting < gWPNum &&
		waiting < MAX_WPARRAY_SIZE && gWPArray[waiting] && gWPArray[waiting]->inuse &&
		!gDeactivated && self->health > 0 && self->client->ps.pm_type == PM_NORMAL &&
		self->client->sess.sessionTeam != TEAM_SPECTATOR && ground == ENTITYNUM_WORLD) {
		wpobject_t *previous = bs->wpCurrent;
		const int direction = bs->wpDirection;
		bs->wpCurrent = gWPArray[waiting];
		bs->wpDirection = route->waitDirection;
		// Recheck availability first, so a car arriving exactly on the
		// deadline is boarded instead of needlessly abandoning its route.
		BotWaitForPlatform(bs);
		if (bs->wpCurrent == gWPArray[waiting]) {
			bs->wpCurrent = previous;
			bs->wpDirection = direction;
		}
	}
}

// All boarding points depending on this car must be excluded from a detour.
// Static landings and authored flight/jump links are still valid alternatives.
static void BotBuildLiftAvoidMask(bot_state_t *bs, const wpobject_t *blocked)
{
	memset(botLiftSearchMask, 0, sizeof(botLiftSearchMask));
	const int mover = botLiftDetours[bs->client].waitMoverPlusOne - 1;
	if (!gBotEdit && mover >= 0) {
		for (int i = 0; i < 8; ++i) {
			const botLiftMaskCache_t *cached = &botLiftMaskCache[i];
			if (cached->moverPlusOne == mover + 1 && cached->mapStart == level.startTime &&
				cached->waypointCount == gWPNum && level.time >= cached->time && level.time - cached->time < 500) {
				memcpy(botLiftSearchMask, cached->mask, sizeof(botLiftSearchMask));
				botLiftSearchMask[blocked->index >> 5] |= 1U << (blocked->index & 31);
				return;
			}
		}
	}
	for (int i = 0; i < gWPNum && i < MAX_WPARRAY_SIZE; ++i) {
		const wpobject_t *wp = gWPArray[i];
		if (!wp || !wp->inuse) continue;
		qboolean dependent = qfalse;
		if (mover >= 0 && mover < ENTITYNUM_WORLD &&
			BotLiftIsVerticalMover(&g_entities[mover]) &&
			BotLiftColumnContains(&g_entities[mover], wp->origin) &&
			!wp->forceJumpTo && !(wp->flags & WPFLAG_JUMP)) {
			vec3_t end;
			trace_t floor;
			VectorCopy(wp->origin, end); end[2] -= 64;
			trap_Trace(&floor, wp->origin, NULL, NULL, end, bs->client,
				MASK_SOLID | CONTENTS_BOTCLIP);
			dependent = (wp->flags & WPFLAG_WAITFORFUNC) || floor.entityNum == mover ||
				(!floor.startsolid && !floor.allsolid && floor.fraction >= 1.0f);
		}
		if (dependent) botLiftSearchMask[i >> 5] |= 1U << (i & 31);
	}
	if (mover >= 0) {
		botLiftMaskCache_t *cached = &botLiftMaskCache[botLiftMaskCacheCursor++ & 7];
		cached->moverPlusOne = mover + 1; cached->time = level.time;
		cached->mapStart = level.startTime; cached->waypointCount = gWPNum;
		memcpy(cached->mask, botLiftSearchMask, sizeof(cached->mask));
	}
	botLiftSearchMask[blocked->index >> 5] |= 1U << (blocked->index & 31);
}

// A boarding wait has its own five-second clock. The 350ms command lease is
// refreshed separately; a slow server/think must not restart that deadline.
static qboolean BotWaitForPlatform(bot_state_t *bs)
{
	gentity_t *self = &g_entities[bs->client];
	botLiftDetour_t *route = &botLiftDetours[bs->client];
	vec3_t away, end;
	trace_t floor, occupant;
	VectorSubtract(bs->origin, bs->wpCurrent->origin, away);
	away[2] = 0;
	float distance = VectorNormalize(away);
	const int ground = self->client->ps.groundEntityNum;
	if (bs->wpDestination)
		route->clearanceUntil = 0;
	if (!bs->wpDestination && (bs->wpCamping || bs->beStill > level.time ||
		bs->forceMove_Forward || bs->forceMove_Right || bs->forceMove_Up || !G_CrowdWalker(self))) {
		BotReleaseLiftCommand(bs);
		route->clearanceUntil = 0;
		return qfalse;
	}
	if (BotJetpackOwnsMovement(bs) ||
        (BotGrappleTraversalActive(bs) && (self->client->ps.pm_flags & PMF_GRAPPLE_PULL)) ||
        (self->client->ps.pm_flags & PMF_STUCK_TO_WALL) ||
        self->client->ps.pm_type != PM_NORMAL ||
		ground == ENTITYNUM_NONE || (ground >= 0 && ground < ENTITYNUM_WORLD &&
		g_entities[ground].s.eType == ET_MOVER)) {
		BotClearLiftWait(bs);
		return qfalse;
	}
	const qboolean marked = (bs->wpCurrent->flags & WPFLAG_WAITFORFUNC) != 0;
	const int mover = BotLiftMoverAtWaypoint(bs->wpCurrent);
	qboolean clearingEntrance = route->clearanceUntil > level.time;
	if (!marked && (mover == ENTITYNUM_NONE || bs->wpCurrent->forceJumpTo ||
		(bs->wpCurrent->flags & WPFLAG_JUMP))) {
		BotReleaseLiftCommand(bs);
		return qfalse;
	}
	// An entrance is the car's boarding footprint, not just its waypoint's
	// centre. Bots beside a wide car can already be at the unsupported lip
	// while farther than112 units from that centre.
	qboolean nearEntrance = distance <= 112;
	if (!nearEntrance && mover != ENTITYNUM_NONE) {
		const gentity_t *car = &g_entities[mover];
		float gapSquared = 0;
		for (int axis = 0; axis < 2; ++axis) {
			const float gap = fmaxf(car->r.absmin[axis] - bs->origin[axis],
				fmaxf(bs->origin[axis] - car->r.absmax[axis], 0));
			gapSquared += gap * gap;
		}
		nearEntrance = gapSquared <= 112.0f * 112.0f;
	}
	if (!nearEntrance && !clearingEntrance && !(route->waitDeadline &&
		route->waitWaypointPlusOne == bs->wpCurrent->index + 1)) {
		// A queue's rear also needs the same finite wait. Observe a real
		// living body on the attempted approach; a wall is not a queue.
		vec3_t approach;
		trace_t blocker;
		VectorMA(bs->origin, -fminf(distance, 96), away, approach);
		trap_Trace(&blocker, bs->origin, self->r.mins, self->r.maxs,
			approach, bs->client, MASK_PLAYERSOLID);
		if ((!blocker.startsolid && !blocker.allsolid && blocker.fraction >= 1) ||
			blocker.entityNum < 0 || blocker.entityNum >= ENTITYNUM_WORLD ||
			!g_entities[blocker.entityNum].inuse || !g_entities[blocker.entityNum].client ||
			g_entities[blocker.entityNum].health <= 0) {
			BotReleaseLiftCommand(bs);
			return qfalse;
		}
	}
    // A real nearby vertical mover now has one shared physical-queue owner.
    // Register the route's actual goal before bot combat turns the view away;
    // do not also issue the legacy short wait/boarding command on this tick.
    // Farther-away or absent movers retain the original graph-based approach.
    if (mover != ENTITYNUM_NONE && nearEntrance &&
        !bs->wpCurrent->forceJumpTo && !(bs->wpCurrent->flags & WPFLAG_JUMP)) {
        G_AIRegisterLiftWaypoint(bs->client, bs->wpCurrent->origin,
            bs->wpDestination ? bs->wpDestination->origin : bs->wpCurrent->origin);
        /* The native final-command queue is authoritative ONLY after it has
         * actually accepted this actor. A mocked/absent runner, stale state,
         * or map without a usable car must retain the old timed reroute. */
        if (G_AILiftOwnsClient(bs->client)) {
            BotClearLiftWait(bs);
            return qfalse;
        }
    }
	// Probe boarding height, including routes whose next point is the upper
	// stop. A trace from that upper point would miss a car ready at this floor.
	vec3_t start;
	vec3_t boarding;
	if (mover != ENTITYNUM_NONE && G_AILiftBoardingPoint(self, &g_entities[mover], boarding)) {
		BotClearLiftWait(bs);
		return qfalse;
	}
	VectorCopy(bs->wpCurrent->origin, start);
	start[2] = bs->origin[2] + self->r.mins[2] + STEPSIZE + 1;
	VectorCopy(start, end); end[2] -= STEPSIZE * 3 + 2;
	trap_Trace(&floor, start, NULL, NULL, end, bs->client, MASK_SOLID);
	if (!marked && !floor.startsolid && !floor.allsolid && floor.fraction < 1 &&
		floor.entityNum == ENTITYNUM_WORLD && floor.plane.normal[2] >= 0.7f &&
		fabsf(floor.endpos[2] - (bs->origin[2] + self->r.mins[2])) <= STEPSIZE * 2) {
		BotReleaseLiftCommand(bs);
		return qfalse;
	}
	if (mover == ENTITYNUM_NONE && !floor.startsolid && !floor.allsolid && floor.fraction < 1.0f &&
		floor.plane.normal[2] >= 0.7f && floor.entityNum >= 0 && floor.entityNum < ENTITYNUM_WORLD &&
		(g_entities[floor.entityNum].s.eType == ET_MOVER ||
		(g_entities[floor.entityNum].classname && !Q_strncmp(g_entities[floor.entityNum].classname, "func_", 5)))) {
		if (ground == floor.entityNum) {
			BotClearLiftWait(bs);
			return qfalse;
		}
		if (fabsf(floor.endpos[2] - (bs->origin[2] + self->r.mins[2])) <= STEPSIZE) {
			vec3_t landing;
			VectorCopy(floor.endpos, landing);
			landing[2] += 1 - self->r.mins[2];
			trap_Trace(&occupant, landing, self->r.mins, self->r.maxs, landing, bs->client, CONTENTS_BODY);
			if (!occupant.startsolid && !occupant.allsolid) {
				BotClearLiftWait(bs);
				return qfalse;
			}
		}
	}
	if (!route->waitDeadline || (mover != ENTITYNUM_NONE && route->waitMoverPlusOne &&
		route->waitMoverPlusOne != mover + 1)) {
		route->waitDeadline = level.time + 5000;
		VectorCopy(bs->origin, route->waitOrigin);
		route->retryAt = 0;
	}
	if (mover != ENTITYNUM_NONE) route->waitMoverPlusOne = mover + 1;
	route->waitWaypointPlusOne = bs->wpCurrent->index + 1;
	route->waitDirection = bs->wpDirection;
	bs->liftDetourTime = route->waitDeadline;
	if (level.time >= bs->liftDetourTime && route->retryAt <= level.time) {
		route->retryAt = level.time + 1000 + (bs->client * 23 % 301);
		if (BotDetourFromLift(bs)) {
			BotClearLiftWait(bs);
			return qfalse;
		}
		if (!bs->wpDestination && !clearingEntrance) {
			// With no mandatory objective and no available bypass, make one
			// bounded clearance attempt instead of occupying the entrance
			// forever. Every command still proves floor, hull and body space.
			route->clearanceUntil = level.time + 5000;
			route->clearanceDistance = distance + 128;
			clearingEntrance = qtrue;
		}
	}
    // A launch request owns this command, but only real departure/attachment
    // ends the physical visit. A rejected Force jump or missed hook must not
    // restart the five-second clock. Service its expired detour above before
    // releasing the short boarding command lease for pending traversal.
    if (BotForceTraversalActive(bs) || BotGrappleTraversalActive(bs)) {
        BotReleaseLiftCommand(bs);
        return qfalse;
    }
	if (!nearEntrance && !clearingEntrance) {
		// The far queue keeps its movement/clearance controller. Only the
		// visit deadline is shared with the actual boarding wait.
		BotReleaseLiftCommand(bs);
		return qfalse;
	}
	bs->liftWaitWaypoint = bs->wpCurrent;
	bs->liftWaitUntil = level.time + 350;
	VectorClear(bs->liftWaitDir);
	if (distance < (clearingEntrance ? route->clearanceDistance : 72) && ground == ENTITYNUM_WORLD) {
		if (distance < 1) {
			vec3_t angles = {0, 0, 0};
			angles[YAW] = bs->viewangles[YAW] + 180;
			AngleVectors(angles, away, NULL, NULL);
		}
		if (G_FindCrowdStep(self, away, 36, STEPSIZE * 2))
			VectorCopy(away, bs->liftWaitDir);
		else if (clearingEntrance) {
			// A queue behind this bot can block a straight retreat. Try two
			// stable outward diagonals; neither points back into the car.
			for (int side = 0; side < 2; ++side) {
				vec3_t diagonal;
				const float turn = ((bs->client & 1) ^ side) ? 1.0f : -1.0f;
				diagonal[0] = away[0] - turn * away[1];
				diagonal[1] = away[1] + turn * away[0];
				diagonal[2] = 0;
				VectorNormalize(diagonal);
				if (G_FindCrowdStep(self, diagonal, 36, STEPSIZE * 2)) {
					VectorCopy(diagonal, bs->liftWaitDir);
					break;
				}
			}
		}
	}
	return qtrue;
}

int CheckForFunc(vec3_t org, int ignore)
{
	gentity_t *fent;
	vec3_t under;
	trace_t tr;

	VectorCopy(org, under);

	under[2] -= 64;

	trap_Trace(&tr, org, vec3_origin, vec3_origin, under, ignore, MASK_SOLID);

	if (tr.fraction == 1)
	{
		return 0;
	}

	fent = &g_entities[tr.entityNum];

	if (!fent)
	{
		return 0;
	}

	if (fent->classname && strstr(fent->classname, "func_"))
	{
		return 1; //there's a func brush here
	}

	return 0;
}

//perform pvs check based on rmg or not
qboolean BotPVSCheck( const vec3_t p1, const vec3_t p2 )
{
	if (g_RMG.integer && bot_pvstype.integer)
	{
		vec3_t subPoint;
		VectorSubtract(p1, p2, subPoint);

		if (VectorLengthSquared(subPoint) > 5000.0f * 5000.0f)
		{
			return qfalse;
		}
		return qtrue;
	}

	return trap_InPVS(p1, p2);
}


//get the index to the nearest visible waypoint in the global trail
static int BotNearestVisibleWPExcept(vec3_t org, int ignore, const unsigned int *avoided)
{
	int i;
	float bestdistSq;
	int bestindex;
	vec3_t a, mins, maxs;

	obp_aiNearestWaypointQueries++;
	bestdistSq = g_RMG.integer ? (300.0f * 300.0f) : (800.0f * 800.0f);
	bestindex = -1;

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = -1;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 1;

	for (i = 0; i < gWPNum; i++)
	{
		float distanceSq;

		if (!gWPArray[i] || !gWPArray[i]->inuse || (avoided && i < MAX_WPARRAY_SIZE &&
			(avoided[i >> 5] & (1U << (i & 31)))))
		{
			continue;
		}

		VectorSubtract(org, gWPArray[i]->origin, a);
		distanceSq = VectorLengthSquared(a);
		if (distanceSq >= bestdistSq)
		{
			continue;
		}

		obp_aiNearestWaypointCandidates++;
		if (!g_RMG.integer && !BotPVSCheck(org, gWPArray[i]->origin))
		{
			continue;
		}

		obp_aiNearestWaypointTraces++;
		if (OrgVisibleBox(org, mins, maxs, gWPArray[i]->origin, ignore))
		{
			bestdistSq = distanceSq;
			bestindex = i;
		}
	}

	return bestindex;
}

int GetNearestVisibleWP(vec3_t org, int ignore)
{
	// General visibility queries also serve items/enemies and often pass a
	// literal ignore entity. They must not inherit that client's private route.
	return BotNearestVisibleWPExcept(org, ignore, NULL);
}

//wpDirection
//0 == FORWARD
//1 == BACKWARD

//see if this is a valid waypoint to pick up in our
//current state (whatever that may be)
static int BotCanEnterWaypoint(bot_state_t *bs, int windex, int direction)
{
	if (windex < 0 || windex >= gWPNum || !gWPArray[windex] || !gWPArray[windex]->inuse ||
		BotLiftWaypointBlocked(bs->client, windex))
	{ //bad point index
		return 0;
	}

	if (g_RMG.integer)
	{
		if ((gWPArray[windex]->flags & WPFLAG_RED_FLAG) ||
			(gWPArray[windex]->flags & WPFLAG_BLUE_FLAG))
		{ //red or blue flag, we'd like to get here
			return 1;
		}
	}

	//[NewGametypes][EnhanceImpliment]
	//if (g_gametype.integer == GT_SCENARIO)
	//	return 1;
	//[/NewGametypes]

	if (direction && (gWPArray[windex]->flags & WPFLAG_ONEWAY_FWD))
	{ //we're not travelling in a direction on the trail that will allow us to pass this point
		return 0;
	}
	else if (!direction && (gWPArray[windex]->flags & WPFLAG_ONEWAY_BACK))
	{ //we're not travelling in a direction on the trail that will allow us to pass this point
		return 0;
	}

	if (bs->wpCurrent && gWPArray[windex]->forceJumpTo &&
		gWPArray[windex]->origin[2] > (bs->wpCurrent->origin[2]+64) &&
		!(bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK)) &&
		bs->cur_ps.fd.forcePowerLevel[FP_LEVITATION] < gWPArray[windex]->forceJumpTo)
	{ //waypoint requires force jump level greater than our current one to pass
		return 0;
	}

	return 1;
}


int PassWayCheck(bot_state_t *bs, int windex)
{
	return BotCanEnterWaypoint(bs, windex, bs->wpDirection);
}

// Older route files use 999 for a marked jump with no explicit level.
static int BotLinkJumpLevel(const wpobject_t *from, const wpneighbor_t *link)
{
	if (link->forceJumpTo == 999) {
		float rise = gWPArray[link->num]->origin[2] - from->origin[2];
		return rise > 500 ? 3 : (rise > 256 ? 2 : 1);
	}
	return link->forceJumpTo;
}

static qboolean BotCanUseLink(bot_state_t *bs, const wpneighbor_t *link, int direction)
{
	if (link->num == bs->wpCurrent->index || !BotCanEnterWaypoint(bs, link->num, direction))
		return qfalse;
	return (BotLinkJumpLevel(bs->wpCurrent, link) <= bs->cur_ps.fd.forcePowerLevel[FP_LEVITATION] ||
		(bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))) ? qtrue : qfalse;
}

// Build prefix sums once for normal play. The waypoint editor may mutate
// entries without changing gWPNum, so editor mode rebuilds at most once/frame.
static void OBP_RebuildTrailDistanceCache(void)
{
	int i;
	int count = gWPNum;

	if (count < 0)
	{
		count = 0;
	}
	else if (count > MAX_WPARRAY_SIZE)
	{
		count = MAX_WPARRAY_SIZE;
	}

	obp_trailDistancePrefix[0] = 0.0f;
	obp_trailInvalidPrefix[0] = 0;
	obp_trailOneWayBackPrefix[0] = 0;
	obp_trailOneWayForwardPrefix[0] = 0;

	for (i = 0; i < count; i++)
	{
		const wpobject_t *wp = gWPArray[i];
		const qboolean valid = (wp && wp->inuse) ? qtrue : qfalse;

		obp_trailDistancePrefix[i + 1] = obp_trailDistancePrefix[i] +
			(valid ? wp->disttonext : 0.0f);
		obp_trailInvalidPrefix[i + 1] = obp_trailInvalidPrefix[i] +
			(valid ? 0U : 1U);
		obp_trailOneWayBackPrefix[i + 1] = obp_trailOneWayBackPrefix[i] +
			(valid && (wp->flags & WPFLAG_ONEWAY_BACK) ? 1U : 0U);
		obp_trailOneWayForwardPrefix[i + 1] = obp_trailOneWayForwardPrefix[i] +
			(valid && (wp->flags & WPFLAG_ONEWAY_FWD) ? 1U : 0U);
	}

	obp_trailCacheWaypointCount = count;
	obp_trailCacheEditorFrame = level.time;
	obp_trailCacheValid = qtrue;
	obp_aiTrailDistanceCacheRebuilds++;
}

// Tally the distance between two waypoints. V28 preserves the original
// one-way checks while replacing an O(path length) scan with O(1) prefix sums.
float TotalTrailDistance(int start, int end, bot_state_t *bs)
{
	int beginat;
	int endat;
	unsigned int invalidCount;
	unsigned int blockedCount;

	obp_aiTrailDistanceQueries++;

	if (start < 0 || end < 0 || start >= gWPNum || end >= gWPNum ||
		start >= MAX_WPARRAY_SIZE || end >= MAX_WPARRAY_SIZE ||
		!gWPArray[start] || !gWPArray[start]->inuse || !gWPArray[end] || !gWPArray[end]->inuse)
		return -1.0f;
	if (start == end)
		return bs && BotLiftWaypointBlocked(bs->client, start) ? -1.0f : 0.0f;

	if (!obp_trailCacheValid || obp_trailCacheWaypointCount != gWPNum ||
		(gBotEdit && obp_trailCacheEditorFrame != level.time))
	{
		OBP_RebuildTrailDistanceCache();
	}

	beginat = (start > end) ? end : start;
	endat = (start > end) ? start : end;
	if (BotLiftTrailBlocked(bs, beginat, endat))
		return -1.0f;
	invalidCount = obp_trailInvalidPrefix[endat] - obp_trailInvalidPrefix[beginat];
	if (invalidCount)
	{
		return -1.0f;
	}

	if (!g_RMG.integer)
	{
		blockedCount = (end > start)
			? (obp_trailOneWayBackPrefix[endat] - obp_trailOneWayBackPrefix[beginat])
			: (obp_trailOneWayForwardPrefix[endat] - obp_trailOneWayForwardPrefix[beginat]);
		if (blockedCount)
		{
			return -1.0f;
		}
	}

	obp_aiTrailDistanceCacheHits++;
	obp_aiTrailDistanceStepsAvoided += (unsigned int)(endat - beginat);
	return (float)(obp_trailDistancePrefix[endat] - obp_trailDistancePrefix[beginat]);
}
// ---------------------------------------------------------------------------
// OBP R68 combat navigation
//
// Use only state the bot already owns (current waypoint, current/recent enemy,
// waypoint neighbors).  No PVS, LOS, trace, entity-list or client-list work is
// performed here.  This makes branch choices less destination-only during a
// firefight while preserving the R55-R67 64-client perception budget.
// ---------------------------------------------------------------------------
static qboolean BotR68_CombatNavigationActive(const bot_state_t *bs)
{
    if (!bs || !bs->currentEnemy || !bs->currentEnemy->inuse || bs->currentEnemy->health <= 0)
        return qfalse;

    // Match the existing combat-reaction window: enemySeenTime is refreshed to
    // now + ENEMY_FORGET_MS while visible, so this means "seen within ~2 sec".
    if (bs->enemySeenTime <= level.time + (ENEMY_FORGET_MS - (ENEMY_FORGET_MS * 0.2f)))
        return qfalse;

    return qtrue;
}

static float BotR68_CombatWaypointScore(bot_state_t *bs, int candidateIndex,
                                        int defaultIndex, const vec3_t enemyOrg)
{
    const wpobject_t *curWP;
    const wpobject_t *candWP;
    bot_nav_profile_t navp;
    vec3_t toEnemy, toCandidate, side;
    float enemyDist;
    float currentEnemyDist;
    float lateral;
    float preferredLateral;
    float score;
    float candHeightGap;
    float currentHeightGap;
    float stepZ;
    int prevCommit;

    if (!bs || !bs->wpCurrent || candidateIndex < 0 || candidateIndex >= gWPNum)
        return 9999999.0f;

    candWP = gWPArray[candidateIndex];
    curWP = bs->wpCurrent;
    if (!candWP || !candWP->inuse || !PassWayCheck(bs, candidateIndex))
        return 9999999.0f;

    navp = BotNavProfile(bs);
    prevCommit = (bs->client >= 0 && bs->client < MAX_CLIENTS) ? botPrevWPCommitIndex[bs->client] : -1;

    enemyDist = Distance(candWP->origin, enemyOrg);
    currentEnemyDist = Distance(curWP->origin, enemyOrg);
    score = enemyDist;

    // Do not immediately run back through the doorway/corner we just used when
    // another valid combat lane exists.  Existing waypoint history supplies the
    // memory, so R68 adds no bot_state_t fields.
    if (prevCommit >= 0 && candidateIndex == prevCommit)
        score += navp.backtrackPenalty + 520.0f;

    // Strongly discourage a branch that loses a large amount of ground to the
    // known enemy unless it is the only viable path.
    if (enemyDist > currentEnemyDist + 256.0f)
        score += 420.0f;

    // Prefer a stable left/right attack lane per bot instead of every bot
    // entering a doorway on the exact same center line.  This is pure vector
    // arithmetic over already-known waypoint positions.
    VectorSubtract(enemyOrg, curWP->origin, toEnemy);
    toEnemy[2] = 0.0f;
    if (VectorNormalize(toEnemy) > 0.0f)
    {
        side[0] = -toEnemy[1];
        side[1] =  toEnemy[0];
        side[2] = 0.0f;
        VectorSubtract(candWP->origin, curWP->origin, toCandidate);
        toCandidate[2] = 0.0f;
        lateral = DotProduct(toCandidate, side);
        preferredLateral = botStyleCircleDir[bs->client] ? lateral : -lateral;

        if (preferredLateral > 256.0f)
            preferredLateral = 256.0f;
        else if (preferredLateral < -256.0f)
            preferredLateral = -256.0f;

        score -= preferredLateral * 0.28f;
    }

    // Vertical intelligence: stay on the current level when the enemy is on it,
    // but reward a branch that actually closes a meaningful height difference.
    currentHeightGap = fabs(enemyOrg[2] - curWP->origin[2]);
    candHeightGap = fabs(enemyOrg[2] - candWP->origin[2]);
    stepZ = fabs(candWP->origin[2] - curWP->origin[2]);

    score += candHeightGap * 0.18f;
    if (currentHeightGap < 96.0f && stepZ > 112.0f)
        score += 180.0f;
    else if (currentHeightGap > 128.0f && candHeightGap + 48.0f < currentHeightGap)
        score -= 110.0f;

    // Preserve the existing per-style jump/cover navigation preferences.
    if ((candWP->flags & (WPFLAG_SNIPEORCAMP | WPFLAG_SNIPEORCAMPSTAND | WPFLAG_NOVIS)) &&
        navp.coverPreference != 0.0f)
    {
        score -= navp.coverPreference * 90.0f;
    }
    if (((candWP->flags & WPFLAG_JUMP) || candWP->forceJumpTo) && navp.jumpAversion != 0.0f)
    {
        score += navp.jumpAversion * 140.0f;
    }

    return score;
}

// Return -1 when normal waypoint progression should be used.  Otherwise return
// the default next point or a connected branch that is meaningfully better for
// the current combat geometry.
static int BotR68_SelectCombatNextWaypoint(bot_state_t *bs, int defaultIndex)
{
    vec3_t enemyOrg;
    float defaultScore = 9999999.0f;
    float bestScore = 9999999.0f;
    int bestIndex = -1;
    int i, neighborCount;

    if (!BotR68_CombatNavigationActive(bs) || !bs->wpCurrent)
        return -1;

    if (bs->currentEnemy->client)
        VectorCopy(bs->currentEnemy->client->ps.origin, enemyOrg);
    else
        VectorCopy(bs->currentEnemy->r.currentOrigin, enemyOrg);

    if (defaultIndex >= 0 && defaultIndex < gWPNum && gWPArray[defaultIndex] &&
        gWPArray[defaultIndex]->inuse && PassWayCheck(bs, defaultIndex))
    {
        defaultScore = BotR68_CombatWaypointScore(bs, defaultIndex, defaultIndex, enemyOrg);
        bestScore = defaultScore;
        bestIndex = defaultIndex;
    }

    neighborCount = bs->wpCurrent->neighbornum;
    if (neighborCount > MAX_NEIGHBOR_SIZE)
        neighborCount = MAX_NEIGHBOR_SIZE;

    for (i = 0; i < neighborCount; ++i)
    {
        int candidateIndex = bs->wpCurrent->neighbors[i].num;
        float score;

        if (candidateIndex == defaultIndex)
            continue;
        if (candidateIndex < 0 || candidateIndex >= gWPNum ||
            !gWPArray[candidateIndex] || !gWPArray[candidateIndex]->inuse ||
            !PassWayCheck(bs, candidateIndex))
        {
            continue;
        }

        score = BotR68_CombatWaypointScore(bs, candidateIndex, defaultIndex, enemyOrg);
        if (score < bestScore)
        {
            bestScore = score;
            bestIndex = candidateIndex;
        }
    }

    if (bestIndex < 0)
        return -1;

    // If the ordinary next waypoint is valid, only abandon it for a branch with
    // a real tactical advantage.  This prevents branch jitter from tiny score
    // differences while still allowing flanks/vertical pursuit.
    if (bestIndex != defaultIndex && defaultScore < 9999990.0f && bestScore > defaultScore - 36.0f)
        return defaultIndex;

    return bestIndex;
}

// A local route connection must follow ordinary nearby floor. Ignore temporary
// bodies when choosing a waypoint, but keep world hull clearance and continuous
// support; the traffic solver still handles those bodies while actually walking.
static qboolean BotGroundConnectionAt(gentity_t *self, const vec3_t origin,
	const vec3_t goal, vec3_t endpoint)
{
	vec3_t direction;
	VectorSubtract(goal, origin, direction);
	direction[2] = 0;
	const float distance = VectorNormalize(direction);
	return distance <= 192.0f &&
		G_FindGroundPathAt(self, origin, direction, distance, STEPSIZE * 2, endpoint);
}

static qboolean BotGroundWaypointReachable(bot_state_t *bs, const wpobject_t *wp)
{
	vec3_t endpoint;
	return BotGroundConnectionAt(&g_entities[bs->client], bs->origin, wp->origin, endpoint) &&
		fabsf(endpoint[2] - wp->origin[2]) <= STEPSIZE + 1.0f;
}

// Only an expired lift wait may need this longer approach proof. Authored
// adjacent trail points can be 400 units apart (800 on RMG); restricting every
// detour start to the ordinary 192-unit handoff range can strand a valid route.
// Check one prior trail point in at most five complete short ground segments.
static qboolean BotLiftApproachReachable(bot_state_t *bs, const wpobject_t *wp)
{
	if (DistanceSquared(bs->origin, wp->origin) > 800.0f * 800.0f ||
		fabsf(wp->origin[2] - bs->origin[2]) > 64.0f)
		return qfalse;
	vec3_t position, direction, endpoint;
	VectorCopy(bs->origin, position);
	VectorSubtract(wp->origin, position, direction);
	direction[2] = 0;
	float remaining = VectorNormalize(direction);
	for (int segment = 0; remaining > 0.0f && segment < 5; ++segment) {
		const float distance = fminf(192, remaining);
		if (!G_FindGroundPathAt(&g_entities[bs->client], position, direction,
			distance, STEPSIZE * 2, endpoint))
			return qfalse;
		VectorCopy(endpoint, position);
		remaining -= distance;
	}
	VectorSubtract(wp->origin, position, endpoint);
	return remaining <= 0.0f && endpoint[0] * endpoint[0] + endpoint[1] * endpoint[1] <= 1.0f &&
		fabsf(endpoint[2]) <= STEPSIZE + 1.0f;
}

// A static floor proof does not reserve a lane through living actors. A
// repaired entry that makes no real progress must hand control back to ordinary
// routing before it can create a persistent opposing file in a crowded area.
static void BotMonitorGroundEntry(bot_state_t *bs)
{
	botGroundEntryProbe_t *probe = &botGroundEntryProbes[bs->client];
	if (!probe->progressAt)
		return;
	gentity_t *self = &g_entities[bs->client];
	if (!bs->wpCurrent || bs->wpCurrent->index != probe->progressWaypoint ||
		!G_CrowdWalker(self) || BotJetpackOwnsMovement(bs) ||
		BotForceTraversalActive(bs) || BotGrappleTraversalActive(bs) ||
		bs->forceMove_Forward || bs->forceMove_Right || bs->forceMove_Up ||
		bs->wpCamping || BotLiftRouteActive(bs) || bs->wpCurrent->forceJumpTo ||
		(bs->wpCurrent->flags & (WPFLAG_JUMP | WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC))) {
		probe->progressAt = 0;
		return;
	}
	if (bs->beStill > level.time ||
		DistanceSquared(probe->progressOrigin, self->client->ps.origin) >= 16.0f * 16.0f) {
		probe->progressAt = level.time;
		VectorCopy(self->client->ps.origin, probe->progressOrigin);
		return;
	}
	if (level.time - probe->progressAt < 1500)
		return;
	probe->progressAt = 0;
	// Permit a full existing twenty-second crowd-clearance interval before
	// proposing another static entry. The destination and combat state stay
	// owned by normal AI; only this failed local diversion expires.
	probe->pauseUntil = level.time + 20000;
	probe->until = probe->retryAt = 0;
	probe->candidate = probe->afterIndex = -1;
	probe->afterDistance = -1;
	bs->wpSeenTime = bs->wpTravelTime = 0;
}

static void BotTrackGroundEntry(bot_state_t *bs, int candidate, int visible)
{
	if (candidate == visible)
		return;
	botGroundEntryProbe_t *probe = &botGroundEntryProbes[bs->client];
	if (!probe->progressAt) {
		probe->progressAt = level.time;
		VectorCopy(g_entities[bs->client].client->ps.origin, probe->progressOrigin);
	}
	probe->progressWaypoint = candidate;
}

// World-floor reachability deliberately ignores temporary bodies. Admitting
// a new entry into immediate live traffic can nevertheless create counterflow
// before ordinary avoidance gets a chance to clear the original file. Defer
// that substitution; the original visible waypoint and crowd handling remain
// active and the bounded probe can reconsider once the first stride is clear.
static qboolean BotGroundEntryBodyBlocked(bot_state_t *bs, int candidate)
{
	gentity_t *self = &g_entities[bs->client];
	vec3_t direction, end;
	VectorSubtract(gWPArray[candidate]->origin, self->client->ps.origin, direction);
	direction[2] = 0;
	const float distance = VectorNormalize(direction);
	if (distance < 1)
		return qfalse;
	VectorMA(self->client->ps.origin, fminf(38, distance), direction, end);
	trace_t body;
	trap_Trace(&body, self->client->ps.origin, self->r.mins, self->r.maxs,
		end, self->s.number, CONTENTS_BODY);
	return (body.startsolid || body.allsolid || body.fraction < 1) &&
		body.entityNum >= 0 && body.entityNum < ENTITYNUM_WORLD &&
		g_entities[body.entityNum].inuse && g_entities[body.entityNum].client &&
		g_entities[body.entityNum].health > 0;
}

// After an actual unsupported ground command, rejoin the authored trail at a
// node the standing hull can reach. Visibility alone is insufficient on open
// balconies: the geometrically closest node may be on the opposite bank.
// Test at most sixteen ordinary entries in one batch. Failed stationary scans
// resume with the next batch after a short cooldown, so sixteen closer nodes
// across a rift cannot hide the sole reachable entry forever. There is no
// per-frame world trace across the whole waypoint set.
static int BotRepairGroundEntry(bot_state_t *bs, int visible, const unsigned int *avoided)
{
	botGroundEntryProbe_t *probe = &botGroundEntryProbes[bs->client];
	gentity_t *self = &g_entities[bs->client];
	if (probe->pauseUntil > level.time || probe->until <= level.time || !G_CrowdWalker(self) ||
		BotJetpackOwnsMovement(bs) || BotForceTraversalActive(bs) || BotGrappleTraversalActive(bs) ||
		bs->forceMove_Forward || bs->forceMove_Right || bs->forceMove_Up ||
		(visible >= 0 && (gWPArray[visible]->forceJumpTo ||
		(gWPArray[visible]->flags & (WPFLAG_JUMP | WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC)) ||
		BotLiftMoverAtWaypoint(gWPArray[visible]) != ENTITYNUM_NONE)))
		return visible;
	const qboolean moved = DistanceSquared(probe->origin, bs->origin) >= 16.0f * 16.0f;
	if (probe->retryAt > level.time && !moved) {
		const int candidate = probe->candidate;
		if (candidate < 0)
			return visible;
		const int direction = bs->wpDestination && candidate != bs->wpDestination->index ?
			candidate > bs->wpDestination->index : bs->wpDirection;
		if (candidate < gWPNum && gWPArray[candidate] && gWPArray[candidate]->inuse &&
			!gWPArray[candidate]->forceJumpTo &&
			!(gWPArray[candidate]->flags & (WPFLAG_JUMP | WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC)) &&
			(!avoided || !(avoided[candidate >> 5] & (1U << (candidate & 31)))) &&
			BotCanEnterWaypoint(bs, candidate, direction)) {
			if (candidate != visible && BotGroundEntryBodyBlocked(bs, candidate))
				return visible;
			bs->wpDirection = direction;
			BotTrackGroundEntry(bs, candidate, visible);
			return candidate;
		}
	}
	if (!probe->retryAt || moved) {
		probe->afterIndex = -1;
		probe->afterDistance = -1;
		VectorCopy(bs->origin, probe->origin);
	}
	probe->retryAt = level.time + 500 + ((bs->client * 37) % 101);
	probe->candidate = -1;
	int nearest[16], count = 0;
	float distances[16];
	const float range = g_RMG.integer ? 300.0f : 800.0f;
	for (int i = 0; i < gWPNum && i < MAX_WPARRAY_SIZE; ++i) {
		wpobject_t *wp = gWPArray[i];
		if (!wp || !wp->inuse || wp->forceJumpTo ||
			(wp->flags & (WPFLAG_JUMP | WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC)) ||
			(avoided && (avoided[i >> 5] & (1U << (i & 31)))))
			continue;
		const int direction = bs->wpDestination && i != bs->wpDestination->index ?
			i > bs->wpDestination->index : bs->wpDirection;
		if (!BotCanEnterWaypoint(bs, i, direction))
			continue;
		// Keep the ordering tied to this scan's origin until actual movement
		// starts a new scan. Small idle shuffles cannot skip or repeat batches.
		const float distance = DistanceSquared(probe->origin, wp->origin);
		if (distance < probe->afterDistance ||
			(distance == probe->afterDistance && i <= probe->afterIndex))
			continue;
		if (distance >= range * range || (count == 16 && distance >= distances[15]))
			continue;
		int slot = count < 16 ? count++ : 15;
		while (slot > 0 && distance < distances[slot - 1]) {
			nearest[slot] = nearest[slot - 1];
			distances[slot] = distances[slot - 1];
			--slot;
		}
		nearest[slot] = i;
		distances[slot] = distance;
	}
	for (int n = 0; n < count; ++n) {
		const wpobject_t *wp = gWPArray[nearest[n]];
		vec3_t position, direction, endpoint;
		VectorCopy(bs->origin, position);
		VectorSubtract(wp->origin, position, direction);
		direction[2] = 0;
		float remaining = VectorNormalize(direction);
		for (int segment = 0; remaining > 0 && segment < 5; ++segment) {
			const float distance = fminf(192, remaining);
			if (!G_FindGroundPathAt(self, position, direction, distance, STEPSIZE * 2, endpoint))
				break;
			VectorCopy(endpoint, position);
			remaining -= distance;
		}
		if (remaining > 0 || fabsf(position[2] - wp->origin[2]) > STEPSIZE + 1.0f)
			continue;
		if (nearest[n] != visible && BotGroundEntryBodyBlocked(bs, nearest[n])) {
			// Give a short queue its normal clearance window. Once the actual
			// route-progress timer has expired, this occupied entry must not
			// hide every other supported candidate in the bounded batch.
			if (botRouteProgress[bs->client].stalledMS < BOT_ROUTE_STALL_MS)
				return visible;
			continue;
		}
		probe->candidate = nearest[n];
		probe->afterIndex = -1;
		probe->afterDistance = -1;
		if (bs->wpDestination && probe->candidate != bs->wpDestination->index)
			bs->wpDirection = probe->candidate > bs->wpDestination->index;
		BotTrackGroundEntry(bs, probe->candidate, visible);
		return probe->candidate;
	}
	probe->afterIndex = count == 16 ? nearest[count - 1] : -1;
	probe->afterDistance = count == 16 ? distances[count - 1] : -1;
	// A direct ground connection is sufficient, not necessary: a valid
	// entry may need a short alignment around a pillar. Keep the ordinary
	// visible waypoint while searching as well as after an exhausted scan;
	// even temporary no-waypoint intervals can starve local recovery. Only
	// a positively proved entry replaces it. The final movement guard still
	// checks every command, including an unsafe original visible entry.
	return visible;
}

static void BotCommitLiftRouteWaypoint(bot_state_t *bs, int index)
{
	botLiftDetour_t *route = &botLiftDetours[bs->client];
	bs->wpCurrent = gWPArray[index];
	if (route->routeCursor + 1 < route->routeCount)
		bs->wpDirection = bs->botRoute[route->routeCursor + 1] < index;
	BotCommitToWaypoint(bs, index);
	bs->wpSeenTime = level.time + 1500;
	bs->wpTravelTime = level.time + 10000;
	bs->wpSwitchTime = level.time + 3000;
	bs->nextRouteOptimizeTime = level.time + 3000;
	VectorCopy(bs->wpCurrent->origin, bs->goalPosition);
	if (route->avoidUntil < level.time + 5000)
		route->avoidUntil = level.time + 5000;
}

static qboolean BotAdvanceLiftDetour(bot_state_t *bs, const wpobject_t *touched)
{
	botLiftDetour_t *route = &botLiftDetours[bs->client];
	if (!route->routeCount || route->routeCursor >= route->routeCount ||
		route->routeCursor < 0 || bs->botRoute[route->routeCursor] != touched->index)
		return qfalse;
	if (bs->wpCurrent != touched ||
		(bs->wpDestination ? bs->wpDestination->index != route->routeGoal :
		 (!(route->trafficDetour && route->localContinuation) && touched->index != route->routeGoal))) {
		route->routeCount = 0;
		return qfalse;
	}
	if (++route->routeCursor >= route->routeCount) {
		route->routeCount = 0;
		if (route->trafficDetour && route->localContinuation && !bs->wpDestination) {
			// Arriving from the other side must not reverse the original
			// roaming flow back into the queue. Normal PassWayCheck still
			// validates the continuation in the caller before it advances.
			bs->wpDirection = route->localDirection;
			// A one-node alternative may finish in this same AI update,
			// before the progress observer adopts its new onward target.
			botRouteProgress[bs->client].goalPlusOne = 0;
			botRouteProgress[bs->client].localVisitUntil = 0;
			return qfalse;
		}
		return qtrue;
	}
	const int next = bs->botRoute[route->routeCursor];
	if (next < 0 || next >= gWPNum || !gWPArray[next] || !gWPArray[next]->inuse ||
		BotLiftWaypointBlocked(bs->client, next)) {
		if (route->trafficDetour && route->localContinuation && !bs->wpDestination)
			bs->wpDirection = route->localDirection;
		route->routeCount = 0;
		bs->wpSeenTime = 0;
		return qtrue;
	}
	// Select the same admissible edge that the graph search would use. An
	// adjacent trail node may also have an explicit jump link, and duplicate
	// links can have different Force requirements.
	const int jump = BotWaypointRouteJumpLevel(bs, touched->index, next);
	if (jump < 0) {
		if (route->trafficDetour && route->localContinuation && !bs->wpDestination)
			bs->wpDirection = route->localDirection;
		route->routeCount = 0;
		bs->wpSeenTime = 0;
		return qtrue;
	}
	BotCommitLiftRouteWaypoint(bs, next);
	if (jump) {
#ifndef FORCEJUMP_INSTANTMETHOD
		if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK)) {
			gclient_t *client = g_entities[bs->client].client;
			client->jetPackOn = qtrue;
			client->ps.pm_type = PM_JETPACK;
			bs->cur_ps.eFlags |= EF_JETPACK | EF_JETPACK_ACTIVE | EF_JETPACK_FLAMING;
		}
		bs->forceJumpChargeTime = level.time + 1000;
		bs->beStill = level.time + 1000;
		bs->forceJumping = bs->forceJumpChargeTime;
#else
		bs->beStill = level.time + 500;
		bs->jumpTime = level.time + jump * 1200;
		bs->jDelay = level.time + 200;
		bs->forceJumping = bs->jumpTime;
#endif
	}
	return qtrue;
}

// Once the five-second boarding deadline expires, search the authored graph
// around the blocked lift. Backtracking to the approach junction is valid; a
// mere linear trail-distance score could only select routes through the lift.
static int BotLiftOnwardWaypoint(bot_state_t *bs)
{
	const int navigationFlags = WPFLAG_NOVIS | WPFLAG_ONEWAY_FWD | WPFLAG_ONEWAY_BACK |
		WPFLAG_CALCULATED | WPFLAG_NEVERONEWAY | WPFLAG_REDONLY | WPFLAG_BLUEONLY;
	int previous = bs->wpCurrent->index;
	for (int step = 0; step < 16; ++step) {
		const int next = previous + (bs->wpDirection ? -1 : 1);
		if (next < 0 || next >= gWPNum || next >= MAX_WPARRAY_SIZE ||
			!gWPArray[next] || !gWPArray[next]->inuse || gWPArray[next]->forceJumpTo ||
			BotWaypointRouteJumpLevel(bs, previous, next) != 0)
			return -1;
		const wpobject_t *wp = gWPArray[next];
		if (!(botLiftSearchMask[next >> 5] & (1U << (next & 31))))
			return (wp->flags & ~navigationFlags) ? -1 : next;
		// Only skip other boarding points depending on this same car. An
		// authored action/objective or ability link is never skipped.
		if (wp->flags & ~(navigationFlags | WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC))
			return -1;
		previous = next;
	}
	return -1;
}

static qboolean BotDetourFromLift(bot_state_t *bs)
{
	wpobject_t *blocked = bs->wpCurrent;
	if (!blocked || blocked->index < 0 || blocked->index >= gWPNum || blocked->index >= MAX_WPARRAY_SIZE ||
		bs->client < 0 || bs->client >= MAX_CLIENTS ||
		g_entities[bs->client].client->ps.groundEntityNum != ENTITYNUM_WORLD || blocked == bs->wpDestination)
		return qfalse;
	const qboolean local = bs->wpDestination == NULL;
	if (local && (!G_CrowdWalker(&g_entities[bs->client]) || bs->wpCamping ||
		bs->beStill > level.time || bs->forceMove_Forward || bs->forceMove_Right || bs->forceMove_Up))
		return qfalse;
	BotBuildLiftAvoidMask(bs, blocked);
	const int goal = local ? BotLiftOnwardWaypoint(bs) : bs->wpDestination->index;
	if (goal < 0)
		return qfalse;
	int nearest[16], starts[16], count = 0, startCount = 0;
	float distances[16];
	for (int i = 0; i < gWPNum && i < MAX_WPARRAY_SIZE; ++i) {
		wpobject_t *wp = gWPArray[i];
		if (!wp || !wp->inuse || (botLiftSearchMask[i >> 5] & (1U << (i & 31))) || wp->forceJumpTo ||
			(wp->flags & (WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC | WPFLAG_JUMP)) ||
			fabsf(wp->origin[2] - bs->origin[2]) > 64.0f)
			continue;
		const float distance = DistanceSquared(bs->origin, wp->origin);
		if (distance > 192.0f * 192.0f || (count == 16 && distance >= distances[15]))
			continue;
		int slot = count < 16 ? count++ : 15;
		while (slot > 0 && distance < distances[slot - 1]) {
			nearest[slot] = nearest[slot - 1];
			distances[slot] = distances[slot - 1];
			--slot;
		}
		nearest[slot] = i;
		distances[slot] = distance;
	}
	for (int i = 0; i < count; ++i)
		if (BotTrafficApproachReachable(bs, gWPArray[nearest[i]]))
			starts[startCount++] = nearest[i];
	int length = startCount ? BotWaypointRouteAvoidingMask(bs, starts, startCount,
		goal, botLiftSearchMask, bs->botRoute, MAX_WPARRAY_SIZE) : 0;
	if (length <= 0) {
		// Try the authored point we approached from only after the nearby
		// starts fail. This adds one bounded proof/search at a rare timeout,
		// not sixteen long traces on every navigation update.
		const int previous = blocked->index + (bs->wpDirection ? 1 : -1);
		if (!BotCanEnterWaypoint(bs, previous, previous < blocked->index) ||
			gWPArray[previous]->forceJumpTo ||
			(gWPArray[previous]->flags & (WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC | WPFLAG_JUMP)) ||
			!BotLiftApproachReachable(bs, gWPArray[previous]) ||
			!BotTrafficApproachReachable(bs, gWPArray[previous]))
			return qfalse;
		length = BotWaypointRouteAvoidingMask(bs, &previous, 1, goal,
			botLiftSearchMask, bs->botRoute, MAX_WPARRAY_SIZE);
		if (length <= 0)
			return qfalse;
	}
	botLiftDetour_t *route = &botLiftDetours[bs->client];
	// A roaming bypass is a bounded local walking visit, using the existing
	// local-route follower/expiry without inventing a strategic destination.
	route->trafficDetour = local;
	route->localContinuation = local;
	route->localDirection = bs->wpDirection;
	if (local)
		botRouteProgress[bs->client].localVisitUntil = level.time + BOT_ROUTE_AVOID_MS;
	route->avoidIndex = blocked->index;
	memcpy(route->avoidMask, botLiftSearchMask, sizeof(route->avoidMask));
	route->avoidUntil = level.time + 15000;
	route->routeGoal = goal;
	route->routeCount = length;
	route->routeCursor = 0;
	bs->beStill = 0;
	BotCommitLiftRouteWaypoint(bs, bs->botRoute[0]);
	return qtrue;
}

/* R186 bridge from the shared physical car controller to the existing
 * authored waypoint bypass.  The shared controller does not rewrite bot
 * goals or routes directly: only this existing graph search may choose a
 * walkable bypass.  With no bypass, explicitly release the bad waypoint
 * and exclude that car so normal route reacquisition can try elsewhere. */
qboolean BotTrafficLiftReroute(int clientNum,int moverNum)
{
    bot_state_t *bs;
    botLiftDetour_t *route;
    qboolean diverted;
    if(clientNum<0 || clientNum>=MAX_CLIENTS)return qfalse;
    bs=BotAI_GetState(clientNum);
    if(!bs || !bs->inuse || !g_entities[clientNum].client)
        return qfalse;
    route=&botLiftDetours[clientNum];
    BotClearLiftWait(bs);
    route->waitMoverPlusOne=moverNum>=0 ? moverNum+1 : 0;
    route->waitWaypointPlusOne=bs->wpCurrent ? bs->wpCurrent->index+1 : 0;
    VectorCopy(bs->origin,route->waitOrigin);
    diverted=BotDetourFromLift(bs);
    if(!diverted) {
        if(bs->wpCurrent && bs->wpCurrent->inuse &&
           bs->wpCurrent->index>=0 && bs->wpCurrent->index<MAX_WPARRAY_SIZE)
            BotBuildLiftAvoidMask(bs,bs->wpCurrent);
        memcpy(route->avoidMask,botLiftSearchMask,sizeof(route->avoidMask));
        route->avoidUntil=level.time+BOT_ROUTE_AVOID_MS;
        route->routeCount=route->routeCursor=0;
        /* A failed graph search is NOT a reason to run into the same
         * entrance again for ten seconds. Nearby-route reacquisition will
         * honour the temporary avoid mask. */
        bs->wpCurrent=NULL;
        bs->wpSeenTime=bs->wpTravelTime=0;
    }
    route->waitDeadline=0;
    route->waitMoverPlusOne=0;
    route->waitWaypointPlusOne=0;
    return diverted;
}

void BotTrafficLiftSetAvoidUntil(int clientNum,const vec3_t centre,int until)
{
    botLiftDetour_t *route;
    (void)centre;
    if(clientNum<0 || clientNum>=MAX_CLIENTS)return;
    route=&botLiftDetours[clientNum];
    if(until>route->avoidUntil)
        route->avoidUntil=until;
}

void BotTrafficLiftExitComplete(int clientNum)
{
    bot_state_t *bs;
    if(clientNum<0 || clientNum>=MAX_CLIENTS)return;
    bs=BotAI_GetState(clientNum);
    if(!bs || !bs->inuse)return;
    BotClearLiftWait(bs);
    /* The boarding waypoint is behind us at another floor. Retain the
     * strategic destination and weapons, but re-acquire a nearby route. */
    if(bs->wpCurrent &&
       (fabsf(bs->wpCurrent->origin[2]-bs->origin[2])>64.0f ||
        (bs->wpCurrent->flags & WPFLAG_WAITFORFUNC))) {
        bs->wpCurrent=NULL;
        bs->wpSeenTime=bs->wpTravelTime=0;
        botLiftDetours[clientNum].routeCount=0;
    }
}

// These are ordinary walking attempts only. Cinematic/script commands, combat
// holds, campers, real lift boarding/riding and ability traversal keep their
// existing owners. An accepted traffic alternative may itself need another
// alternative; it is deliberately not treated as an active lift detour.
static qboolean BotRouteProgressEligible(const bot_state_t *bs)
{
	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS || !bs->wpCurrent ||
		!bs->wpCurrent->inuse || bs->wpCurrent->index < 0 || bs->wpCurrent->index >= gWPNum ||
		bs->wpCurrent->index >= MAX_WPARRAY_SIZE || gBotEdit)
		return qfalse;
	gentity_t *self = &g_entities[bs->client];
	if (!G_CrowdWalker(self) || self->client->ps.groundEntityNum != ENTITYNUM_WORLD ||
		BotJetpackOwnsMovement(bs) || BotForceTraversalActive(bs) || BotGrappleTraversalActive(bs) ||
		bs->forceMove_Forward || bs->forceMove_Right || bs->forceMove_Up || bs->wpCamping ||
		bs->dontGoBack > level.time || bs->runningLikeASissy > level.time ||
		(!bs->wpDestination && botRouteProgress[bs->client].localPauseUntil > level.time) ||
		bs->beStill > level.time || (bs->liftWaitWaypoint && bs->liftWaitUntil > level.time) ||
		DistanceSquared(bs->goalPosition, bs->wpCurrent->origin) > 96.0f * 96.0f ||
		(bs->currentEnemy && bs->frame_Enemy_Vis && bs->frame_Enemy_Len < 192.0f) ||
		bs->wpCurrent->forceJumpTo ||
		(bs->wpCurrent->flags & (WPFLAG_JUMP | WPFLAG_DUCK | WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC)) ||
		(BotLiftRouteActive(bs) && !botLiftDetours[bs->client].trafficDetour))
		return qfalse;
	return qtrue;
}

static void BotObserveRouteProgress(bot_state_t *bs, const bot_input_t *bi, qboolean held)
{
	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS)
		return;
	botRouteProgress_t *progress = &botRouteProgress[bs->client];
	if (progress->lastTime > level.time)
		memset(progress, 0, sizeof(*progress));
	const int elapsed = progress->lastTime ? level.time - progress->lastTime : 0;
	progress->lastTime = level.time;
	if (bs->wpDestination)
		progress->localVisitUntil = progress->localPauseUntil = 0;
	if (held || !BotRouteProgressEligible(bs)) {
		progress->stalledMS = progress->observedPlusOne = progress->lastAttempt = 0;
		progress->searching = qfalse;
		return;
	}
	vec3_t direction, toward;
	VectorSubtract(bs->wpCurrent->origin, g_entities[bs->client].client->ps.origin, toward);
	toward[2] = 0;
	const float distance = VectorNormalize(toward);
	// Local combat footwork is not a request to advance along the authored
	// trail. Observe the actual composed input before collision/cliff braking.
	if (!BotInputHorizontalDirection(bi, direction) || DotProduct(direction, toward) < 0.5f)
		return;
	if (progress->lastAttempt && level.time - progress->lastAttempt > 1000) {
		progress->stalledMS = 0;
		progress->searching = qfalse;
	}
	progress->lastAttempt = level.time;
	const qboolean local = bs->wpDestination == NULL;
	const botLiftDetour_t *route = &botLiftDetours[bs->client];
	const int goal = !local ? bs->wpDestination->index + 1 :
		BotLiftRouteActive(bs) && route->localContinuation ? route->routeGoal + 1 : bs->wpCurrent->index + 1;
	if (progress->localGoal != local || (!local && progress->goalPlusOne != goal)) {
		progress->stalledMS = progress->observedPlusOne = 0;
		progress->searching = qfalse;
	}
	// A local waypoint is replaceable by normal navigation, unlike an actual
	// strategic destination. Adopt its new continuation without restarting
	// the no-progress deadline or measuring progress against a fresh baseline.
	if (local && (progress->goalPlusOne != goal || !progress->localGoal))
		progress->localDirection = bs->wpDirection;
	progress->goalPlusOne = goal;
	progress->localGoal = local;
	// Keep one progress target across visibility expiry/reacquisition. Walking
	// back to the same previous node and approaching this leg again must not
	// repeatedly earn a fresh five seconds while the queue goes nowhere.
	if (!progress->observedPlusOne || progress->observedPlusOne > gWPNum ||
		!gWPArray[progress->observedPlusOne - 1] || !gWPArray[progress->observedPlusOne - 1]->inuse) {
		progress->observedPlusOne = bs->wpCurrent->index + 1;
		progress->bestDistance = distance;
	} else {
		vec3_t remaining;
		VectorSubtract(gWPArray[progress->observedPlusOne - 1]->origin,
			g_entities[bs->client].client->ps.origin, remaining);
		remaining[2] = 0;
		const float progressDistance = VectorLength(remaining);
		if (progressDistance + 16.0f <= progress->bestDistance) {
			progress->bestDistance = progressDistance;
			progress->stalledMS = 0;
			progress->searching = qfalse;
		}
	}
	if (distance > BOT_WPTOUCH_DISTANCE && elapsed > 0) {
		progress->stalledMS += elapsed < 500 ? elapsed : 500;
		if (progress->stalledMS > BOT_ROUTE_STALL_MS)
			progress->stalledMS = BOT_ROUTE_STALL_MS;
	}
}

static qboolean BotRouteNodeValid(int index)
{
	return index >= 0 && index < gWPNum && index < MAX_WPARRAY_SIZE &&
		gWPArray[index] && gWPArray[index]->inuse;
}

static void BotRememberRouteFailure(bot_state_t *bs, botRouteProgress_t *progress)
{
	const botLiftDetour_t *route = &botLiftDetours[bs->client];
	const int to = BotRouteNodeValid(progress->observedPlusOne - 1) ?
		progress->observedPlusOne - 1 : bs->wpCurrent->index;
	int from = progress->lastReachedPlusOne - 1;
	if (BotLiftRouteActive(bs) && bs->wpCurrent->index == to && route->routeCursor > 0)
		from = bs->botRoute[route->routeCursor - 1];
	if (!BotRouteNodeValid(from) || from == to || BotWaypointRouteJumpLevel(bs, from, to) < 0)
		from = to + (bs->wpDirection ? 1 : -1);
	if (!BotRouteNodeValid(from) || BotWaypointRouteJumpLevel(bs, from, to) < 0)
		from = -1; // no known incoming edge: exclude only this physical entry
	int slot = 0;
	for (int i = 0; i < BOT_ROUTE_BLOCKED_EDGES; ++i) {
		if (progress->blockedFrom[i] == from && progress->blockedTo[i] == to) {
			slot = i;
			break;
		}
		if (progress->blockedUntil[i] < progress->blockedUntil[slot])
			slot = i;
	}
	progress->blockedFrom[slot] = from;
	progress->blockedTo[slot] = to;
	progress->blockedUntil[slot] = level.time + BOT_ROUTE_AVOID_MS;
}

// A fresh entry must not jump over the remembered blocked section and select
// the same corridor again. Test its directed, supported approach against the
// small band around each failed edge; the far endpoint remains legal from a
// different direction. Reverse travel to the approach junction is permitted.
static qboolean BotRouteApproachBlocked(const botRouteProgress_t *progress,
	const vec3_t origin, const vec3_t target)
{
	for (int i = 0; i < BOT_ROUTE_BLOCKED_EDGES; ++i) {
		if (progress->blockedUntil[i] <= level.time ||
			!BotRouteNodeValid(progress->blockedFrom[i]) || !BotRouteNodeValid(progress->blockedTo[i]))
			continue;
		const wpobject_t *from = gWPArray[progress->blockedFrom[i]];
		const wpobject_t *to = gWPArray[progress->blockedTo[i]];
		if (fabsf(origin[2] - from->origin[2]) > 64 || fabsf(target[2] - to->origin[2]) > 64)
			continue;
		vec3_t forward, offset, travel;
		VectorSubtract(to->origin, from->origin, forward);
		forward[2] = 0;
		const float length = VectorNormalize(forward);
		VectorSubtract(target, origin, travel);
		travel[2] = 0;
		const float along = DotProduct(travel, forward);
		if (length < 1 || along <= 1)
			continue;
		VectorSubtract(origin, from->origin, offset);
		const float start = DotProduct(offset, forward);
		const float low = fmaxf(0, start), high = fminf(length, start + along);
		if (high <= low)
			continue;
		const float side = offset[0] * forward[1] - offset[1] * forward[0];
		const float shift = travel[0] * forward[1] - travel[1] * forward[0];
		const float first = side + shift * (low - start) / along;
		const float last = side + shift * (high - start) / along;
		if (first * last <= 0 || fminf(fabsf(first), fabsf(last)) < 32.0f)
			return qtrue;
	}
	return qfalse;
}

// No more than five supported 192-unit segments for a proposed entry. The
// world proof remains independent of transient bodies; this additional body
// admission test prevents choosing a shortcut through the queue just observed.
static qboolean BotTrafficApproachReachable(bot_state_t *bs, const wpobject_t *wp)
{
	gentity_t *self = &g_entities[bs->client];
	vec3_t position, direction, endpoint;
	VectorCopy(self->client->ps.origin, position);
	VectorSubtract(wp->origin, position, direction);
	direction[2] = 0;
	float remaining = VectorNormalize(direction);
	for (int segment = 0; remaining > 0 && segment < 5; ++segment) {
		const float distance = fminf(192, remaining);
		if (!G_FindGroundPathAt(self, position, direction, distance, STEPSIZE * 2, endpoint))
			return qfalse;
		trace_t body;
		trap_Trace(&body, position, self->r.mins, self->r.maxs, endpoint, self->s.number, CONTENTS_BODY);
		if ((body.startsolid || body.allsolid || body.fraction < 1) &&
			body.entityNum >= 0 && body.entityNum < ENTITYNUM_WORLD &&
			g_entities[body.entityNum].inuse && g_entities[body.entityNum].client &&
			g_entities[body.entityNum].health > 0)
			return qfalse;
		VectorCopy(endpoint, position);
		remaining -= distance;
	}
	return remaining <= 0 && fabsf(position[2] - wp->origin[2]) <= STEPSIZE + 1.0f;
}

// Roaming has no mandatory destination at the obstructed intermediate.
// Keep its already selected onward direction and rejoin at that next ordinary
// node. Do not invent a branch across a disconnected trail seam or skip an
// authored action/objective: both nodes and the whole outgoing ground leg
// must be admissible before a local traffic visit can be proposed.
static int BotOrdinaryOnwardWaypoint(bot_state_t *bs)
{
	const wpobject_t *from = bs->wpCurrent;
	const int navigationFlags = WPFLAG_NOVIS | WPFLAG_ONEWAY_FWD | WPFLAG_ONEWAY_BACK |
		WPFLAG_CALCULATED | WPFLAG_NEVERONEWAY | WPFLAG_REDONLY | WPFLAG_BLUEONLY;
	const int next = from->index + (bs->wpDirection ? -1 : 1);
	if (from->forceJumpTo || (from->flags & ~navigationFlags) || !BotRouteNodeValid(next) ||
		gWPArray[next]->forceJumpTo || (gWPArray[next]->flags & ~navigationFlags) ||
		BotLiftWaypointBlocked(bs->client, next) ||
		BotWaypointRouteJumpLevel(bs, from->index, next) != 0)
		return -1;
	const wpobject_t *to = gWPArray[next];
	if (DistanceSquared(from->origin, to->origin) > 800.0f * 800.0f ||
		fabsf(to->origin[2] - from->origin[2]) > 64.0f)
		return -1;
	vec3_t position, direction, endpoint;
	VectorCopy(from->origin, position);
	VectorSubtract(to->origin, position, direction);
	direction[2] = 0;
	float remaining = VectorNormalize(direction);
	for (int segment = 0; remaining > 0 && segment < 5; ++segment) {
		const float distance = fminf(192, remaining);
		if (!G_FindGroundPathAt(&g_entities[bs->client], position, direction,
			distance, STEPSIZE * 2, endpoint))
			return -1;
		VectorCopy(endpoint, position);
		remaining -= distance;
	}
	VectorSubtract(to->origin, position, endpoint);
	return remaining <= 0 && endpoint[0] * endpoint[0] + endpoint[1] * endpoint[1] <= 1.0f &&
		fabsf(endpoint[2]) <= STEPSIZE + 1.0f ? next : -1;
}

// Local continuation is a short visit, not a new permanent destination.
// A failed visit returns control to ordinary navigation for a full clearance
// interval, while its failed directed edges keep their independent expiry.
static void BotReleaseTrafficVisit(bot_state_t *bs)
{
	botLiftDetour_t *route = &botLiftDetours[bs->client];
	botRouteProgress_t *progress = &botRouteProgress[bs->client];
	if (route->trafficDetour && route->routeCount > 0) {
		if (BotLiftRouteActive(bs)) {
			if (!bs->wpDestination && route->localContinuation)
				bs->wpDirection = route->localDirection;
			bs->wpSeenTime = bs->wpTravelTime = 0;
		}
		route->routeCount = 0;
	}
	progress->stalledMS = progress->observedPlusOne = progress->lastAttempt = 0;
	progress->searching = qfalse;
	if (!bs->wpDestination) {
		progress->goalPlusOne = progress->localVisitUntil = 0;
		progress->localPauseUntil = level.time + BOT_ROUTE_AVOID_MS;
	}
}

static qboolean BotDetourFromStalledRoute(bot_state_t *bs)
{
	if (bs && bs->client >= 0 && bs->client < MAX_CLIENTS && !bs->wpDestination &&
		botRouteProgress[bs->client].localVisitUntil > 0 &&
		botRouteProgress[bs->client].localVisitUntil <= level.time) {
		BotReleaseTrafficVisit(bs);
		return qfalse;
	}
	if (!BotRouteProgressEligible(bs))
		return qfalse;
	botRouteProgress_t *progress = &botRouteProgress[bs->client];
	if (progress->stalledMS < BOT_ROUTE_STALL_MS || progress->retryAt > level.time ||
		!progress->lastAttempt || level.time - progress->lastAttempt > 1000 ||
		(bs->wpDestination ? progress->localGoal || progress->goalPlusOne != bs->wpDestination->index + 1 :
		 !progress->localGoal))
		return qfalse;
	progress->retryAt = level.time + 1000 + ((bs->client * 37) % 251);
	// Without a strategic destination, existing ground/visibility recovery
	// owns static geometry failures. A new local visit is justified only by
	// the observed live body queue. Include world collision in this one rare
	// trace so an actor behind a wall cannot masquerade as the obstruction.
	if (!bs->wpDestination && !BotLiftRouteActive(bs)) {
		gentity_t *self = &g_entities[bs->client];
		vec3_t direction, end;
		trace_t obstruction;
		VectorSubtract(bs->wpCurrent->origin, self->client->ps.origin, direction);
		direction[2] = 0;
		const float distance = VectorNormalize(direction);
		VectorMA(self->client->ps.origin, fminf(distance, 96), direction, end);
		trap_Trace(&obstruction, self->client->ps.origin, self->r.mins, self->r.maxs,
			end, self->s.number, MASK_PLAYERSOLID);
		if ((!obstruction.startsolid && !obstruction.allsolid && obstruction.fraction >= 1) ||
			obstruction.entityNum < 0 || obstruction.entityNum >= ENTITYNUM_WORLD ||
			!g_entities[obstruction.entityNum].inuse || !g_entities[obstruction.entityNum].client ||
			g_entities[obstruction.entityNum].health <= 0)
			return qfalse;
		// A body standing before a ledge or static obstruction does not turn
		// an invalid local entry into a traffic-only failure. R176's supported
		// entry repair remains responsible for that underlying geometry.
		if (!BotLiftApproachReachable(bs, bs->wpCurrent))
			return qfalse;
	}
	const qboolean activeLocal = BotLiftRouteActive(bs) && botLiftDetours[bs->client].localContinuation;
	const int goal = bs->wpDestination ? bs->wpDestination->index :
		activeLocal ? botLiftDetours[bs->client].routeGoal : BotOrdinaryOnwardWaypoint(bs);
	if (!BotRouteNodeValid(goal))
		return qfalse;
	// Renew the failure while this same walking attempt is still stalled.
	// Once progress resumes the remembered edge expires normally; a long
	// occupied retreat cannot make an unchanged obstruction eligible again.
	BotRememberRouteFailure(bs, progress);
	if (!progress->searching) {
		progress->searching = qtrue;
		progress->afterIndex = -1;
		progress->afterDistance = -1;
		VectorCopy(g_entities[bs->client].client->ps.origin, progress->scanOrigin);
	}
	botLiftDetour_t *route = &botLiftDetours[bs->client];
	const unsigned int *mask = route->avoidUntil > level.time ? route->avoidMask : NULL;
	int nearest[16], starts[16], count = 0, startCount = 0;
	int blockedFrom[BOT_ROUTE_BLOCKED_EDGES], blockedTo[BOT_ROUTE_BLOCKED_EDGES], numBlocked = 0;
	float distances[16];
	for (int i = 0; i < BOT_ROUTE_BLOCKED_EDGES; ++i)
		if (progress->blockedUntil[i] > level.time && progress->blockedFrom[i] >= 0) {
			blockedFrom[numBlocked] = progress->blockedFrom[i];
			blockedTo[numBlocked++] = progress->blockedTo[i];
		}
	const float range = g_RMG.integer ? 300.0f : 800.0f;
	for (int i = 0; i < gWPNum && i < MAX_WPARRAY_SIZE; ++i) {
		wpobject_t *wp = gWPArray[i];
		if (!wp || !wp->inuse || wp->forceJumpTo ||
			(wp->flags & (WPFLAG_JUMP | WPFLAG_DUCK | WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC)) ||
			(mask && (mask[i >> 5] & (1U << (i & 31)))))
			continue;
		qboolean failedEntry = qfalse;
		for (int edge = 0; edge < BOT_ROUTE_BLOCKED_EDGES; ++edge)
			if (progress->blockedUntil[edge] > level.time && progress->blockedTo[edge] == i) {
				failedEntry = qtrue;
				break;
			}
		if (failedEntry || !BotCanEnterWaypoint(bs, i, i != goal ? i > goal : bs->wpDirection))
			continue;
		const float distance = DistanceSquared(progress->scanOrigin, wp->origin);
		if (distance < progress->afterDistance ||
			(distance == progress->afterDistance && i <= progress->afterIndex) ||
			distance > range * range || (count == 16 && distance >= distances[15]))
			continue;
		int slot = count < 16 ? count++ : 15;
		while (slot > 0 && distance < distances[slot - 1]) {
			nearest[slot] = nearest[slot - 1];
			distances[slot] = distances[slot - 1];
			--slot;
		}
		nearest[slot] = i;
		distances[slot] = distance;
	}
	for (int n = 0; n < count; ++n)
		if (!BotRouteApproachBlocked(progress, g_entities[bs->client].client->ps.origin, gWPArray[nearest[n]]->origin) &&
			BotTrafficApproachReachable(bs, gWPArray[nearest[n]]))
			starts[startCount++] = nearest[n];
	const int length = startCount ? BotWaypointRouteAvoidingEdges(bs, starts, startCount,
		goal, mask, blockedFrom, blockedTo, numBlocked, botTrafficSearchRoute, MAX_WPARRAY_SIZE) : 0;
	progress->afterIndex = count == 16 ? nearest[count - 1] : -1;
	progress->afterDistance = count == 16 ? distances[count - 1] : -1;
	if (length <= 0) {
		// A failed alternative has only the same five-second no-progress
		// lease as ordinary walking. Return ownership to normal recovery;
		// an accepted local path must not suppress it indefinitely.
		if (BotLiftRouteActive(bs) && route->trafficDetour)
			BotReleaseTrafficVisit(bs);
		return qfalse;
	}
	// A short queue is not a reason to take a circuit around an entire map.
	// Allow a bounded amount of extra walking over the existing authored
	// journey, rather than a fixed total limit that excludes distant goals.
	const float trail = TotalTrailDistance(bs->wpCurrent->index, goal, bs);
	float original = bs->wpDestination ?
		fmaxf(Distance(bs->origin, gWPArray[goal]->origin),
			trail >= 0 ? Distance(bs->origin, bs->wpCurrent->origin) + trail : 0) :
		Distance(bs->origin, bs->wpCurrent->origin) + Distance(bs->wpCurrent->origin, gWPArray[goal]->origin);
	if (BotLiftRouteActive(bs) && route->trafficDetour) {
		original = Distance(bs->origin, bs->wpCurrent->origin);
		for (int n = route->routeCursor + 1; n < route->routeCount; ++n)
			original += Distance(gWPArray[bs->botRoute[n - 1]]->origin, gWPArray[bs->botRoute[n]]->origin);
	}
	float alternative = Distance(bs->origin, gWPArray[botTrafficSearchRoute[0]]->origin);
	for (int n = 1; n < length; ++n)
		alternative += Distance(gWPArray[botTrafficSearchRoute[n - 1]]->origin,
			gWPArray[botTrafficSearchRoute[n]]->origin);
	if (alternative > original + BOT_ROUTE_MAX_EXTRA_DISTANCE) {
		if (BotLiftRouteActive(bs) && route->trafficDetour)
			BotReleaseTrafficVisit(bs);
		return qfalse;
	}
	const int localDirection = BotLiftRouteActive(bs) && route->localContinuation ?
		route->localDirection : bs->wpDirection;
	memcpy(bs->botRoute, botTrafficSearchRoute, length * sizeof(bs->botRoute[0]));
	// Retain live lift exclusions, but never reactivate expired ones when the
	// shared accepted-route follower renews its short visibility lease.
	if (!mask)
		memset(route->avoidMask, 0, sizeof(route->avoidMask));
	route->trafficDetour = qtrue;
	route->localContinuation = bs->wpDestination == NULL;
	if (route->localContinuation && !progress->localVisitUntil)
		progress->localVisitUntil = level.time + BOT_ROUTE_AVOID_MS;
	route->localDirection = localDirection;
	route->routeGoal = goal;
	route->routeCount = length;
	route->routeCursor = 0;
	BotCommitLiftRouteWaypoint(bs, bs->botRoute[0]);
	progress->stalledMS = progress->observedPlusOne = 0;
	progress->searching = qfalse;
	return qtrue;
}

// Local clearance can reacquire the last node of a branch with the old
// forward direction. Do not lose a still-reachable destination at that trail
// end: prove the reverse adjacency and every remaining authored edge first.
static qboolean BotReverseOrdinaryTrail(bot_state_t *bs, const wpobject_t *touched)
{
	if (!bs->wpDestination || BotLiftRouteActive(bs) || touched->forceJumpTo ||
		(touched->flags & (WPFLAG_JUMP | WPFLAG_DUCK | WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC)))
		return qfalse;
	const int direction = bs->wpDirection ^ 1;
	const int reverse = touched->index + (direction ? -1 : 1);
	const int goal = bs->wpDestination->index;
	if (!BotCanEnterWaypoint(bs, reverse, direction) ||
		BotWaypointRouteJumpLevel(bs, touched->index, reverse) < 0 ||
		TotalTrailDistance(reverse, goal, bs) < 0)
		return qfalse;
	const int step = reverse < goal ? 1 : -1;
	for (int from = reverse; from != goal; from += step)
		if (BotWaypointRouteJumpLevel(bs, from, from + step) < 0)
			return qfalse;
	bs->wpDirection = direction;
	bs->wpCurrent = gWPArray[reverse];
	return qtrue;
}

// Local clearance can carry a bot past a normal trail point without entering
// its small touch sphere. Recognize progress across the authored next-segment
// plane, not only while an opposing-traffic passage cache happens to be live.
// This prevents a whole file turning back to the same point after stepping to
// the side. Special actions still require their authored touch behavior, and
// the next point must have a checked world corridor and continuous support.
static qboolean BotPassedOrdinaryWaypoint(bot_state_t *bs)
{
	wpobject_t *wp = bs->wpCurrent;
	const botLiftDetour_t *route = &botLiftDetours[bs->client];
	const qboolean accepted = BotLiftRouteActive(bs);
	if (!wp || wp->flags || wp->forceJumpTo || bs->wpCamping ||
		(accepted ? !route->trafficDetour || route->routeCursor + 1 >= route->routeCount :
		 !bs->wpDestination || wp == bs->wpDestination))
		return qfalse;
	// Traffic clearance can pass an accepted ordinary branch point too. Use
	// that route's actual next node, not its unrelated linear neighbor.
	const int next = accepted ? bs->botRoute[route->routeCursor + 1] :
		wp->index + (bs->wpDirection ? -1 : 1);
	if (!BotCanEnterWaypoint(bs, next, next < wp->index) ||
		(accepted && BotWaypointRouteJumpLevel(bs, wp->index, next) != 0) ||
		(gWPArray[next]->flags & (WPFLAG_JUMP | WPFLAG_DUCK | WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC)) ||
		gWPArray[next]->forceJumpTo)
		return qfalse;
	vec3_t onward, offset;
	VectorSubtract(gWPArray[next]->origin, wp->origin, onward);
	onward[2] = 0;
	if (VectorNormalize(onward) < 1.0f)
		return qfalse;
	VectorSubtract(bs->origin, wp->origin, offset);
	if (fabsf(offset[2]) > 64.0f)
		return qfalse;
	offset[2] = 0;
	const float passed = DotProduct(offset, onward);
	if (passed < 2.0f || passed > 192.0f)
		return qfalse;
	VectorMA(offset, -passed, onward, offset);
	const float sideDistance = VectorLength(offset);
	if (sideDistance > 128.0f)
		return qfalse;
	botWaypointPassProbe_t *probe = &botWaypointPassProbes[bs->client];
	if (!gBotEdit && probe->waypoint == wp && probe->nextIndex == next &&
		level.time >= probe->sampleTime && level.time < probe->retryAt &&
		DistanceSquared(bs->origin, probe->origin) < 16.0f * 16.0f)
		return qfalse;
	probe->waypoint = wp;
	probe->nextIndex = next;
	probe->sampleTime = level.time;
	probe->retryAt = level.time + 125 + (bs->client * 13 & 63);
	VectorCopy(bs->origin, probe->origin);
	if (BotGroundWaypointReachable(bs, gWPArray[next])) {
		probe->retryAt = 0;
		return qtrue;
	}
	// At a doorway face, a direct diagonal to the next center point can
	// touch the wall even though a short alignment along that face opens it.
	// Prove both legs before handing the route onward; this is only a graph
	// decision and never changes the actor's position or collision solidity.
	vec3_t aligned, finish;
	VectorSubtract(bs->origin, offset, aligned);
	VectorSubtract(gWPArray[next]->origin, aligned, finish);
	finish[2] = 0;
	if (sideDistance < 1.0f || sideDistance + VectorLength(finish) > 192.0f)
		return qfalse;
	gentity_t *self = &g_entities[bs->client];
	vec3_t landing, endpoint;
	const qboolean reachable = BotGroundConnectionAt(self, bs->origin, aligned, landing) &&
		BotGroundConnectionAt(self, landing, gWPArray[next]->origin, endpoint) &&
		fabsf(endpoint[2] - gWPArray[next]->origin[2]) <= STEPSIZE + 1.0f;
	if (reachable) probe->retryAt = 0;
	return reachable;
}


// Route optimization throttling: don't re-pick "shorter" routes too often


//see if there's a route shorter than our current one to get
//to the final destination we currently desire
void CheckForShorterRoutes(bot_state_t *bs, int newwpindex)
{
    if (!bs || !bs->wpCurrent || !bs->wpDestination || BotR68_CombatNavigationActive(bs) ||
        BotLiftRouteActive(bs))
        return;
    const int clientNum = bs->cur_ps.clientNum;
    if (clientNum < 0 || clientNum >= MAX_CLIENTS || newwpindex != bs->wpCurrent->index ||
        level.time < bs->nextRouteOptimizeTime)
        return;
    const bot_nav_profile_t profile = BotNavProfile(bs);
    bs->nextRouteOptimizeTime = level.time + profile.routeOptimizeIntervalMS;
    const wpobject_t *curWP = bs->wpCurrent;
    const int destination = bs->wpDestination->index;
    const float currentCost = TotalTrailDistance(newwpindex, destination, bs);
    const int threshold = bs->settings.botType == BOT_TAB ? 64 :
                          bs->settings.botType == BOT_HYBRID ? 96 :
                          bs->settings.botType == BOT_AOTC ? 160 : 128;
    float bestCost = currentCost < 0 ? FLT_MAX : currentCost - threshold;
    int bestindex = -1, fj = 0;
    for (int i = 0; i < curWP->neighbornum && i < MAX_NEIGHBOR_SIZE; ++i) {
        const wpneighbor_t *link = &curWP->neighbors[i];
        int direction = link->num == destination ? bs->wpDirection : link->num > destination;
        if (!BotCanUseLink(bs, link, direction))
            continue;
        float tail = TotalTrailDistance(link->num, destination, bs);
        if (tail < 0)
            continue;
        const wpobject_t *next = gWPArray[link->num];
        float cost = Distance(curWP->origin, next->origin) + tail;
        if (tail > 0) {
            int cover = next->flags & (WPFLAG_SNIPEORCAMP | WPFLAG_SNIPEORCAMPSTAND | WPFLAG_NOVIS);
            int jump = (next->flags & WPFLAG_JUMP) || next->forceJumpTo || link->forceJumpTo;
            if (bs->settings.botType == BOT_AOTC)
                cost += (jump ? 220 : 0) - (cover ? 96 : 0);
            else if (bs->settings.botType == BOT_TAB)
                cost += (jump ? 40 : 0) + (cover ? 48 : 0);
            else if (bs->settings.botType == BOT_HYBRID)
                cost += (jump ? 120 : 0) - (cover ? 40 : 0);
        }
        if (cost < bestCost) {
            bestCost = cost;
            bestindex = link->num;
            fj = BotLinkJumpLevel(curWP, link);
        }
    }

    if (bestindex >= 0) {
        gclient_t *client = g_entities[clientNum].client;
        bs->wpCurrent = gWPArray[bestindex];
        if (bestindex != destination)
            bs->wpDirection = bestindex > destination;
        BotCommitToWaypoint(bs, bestindex);
        bs->wpSwitchTime = level.time + 3000;

        if (fj)
        {
#ifndef FORCEJUMP_INSTANTMETHOD
            if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))
            {
                client->jetPackOn = qtrue;
				client->ps.pm_type = PM_JETPACK;
				bs->cur_ps.eFlags |= EF_JETPACK;
                bs->cur_ps.eFlags |= EF_JETPACK_ACTIVE;
                bs->cur_ps.eFlags |= EF_JETPACK_FLAMING;
                bs->jumpHoldTime = ((bs->forceJumpChargeTime - level.time)/2) + level.time;
            }
            bs->forceJumpChargeTime = level.time + 1000;
            bs->beStill = level.time + 1000;
            bs->forceJumping = bs->forceJumpChargeTime;
#else
            bs->beStill = level.time + 500;
            bs->jumpTime = level.time + fj*1200;
            bs->jDelay = level.time + 200;
            bs->forceJumping = bs->jumpTime;
#endif
        }
    }
}


//check for flags on the waypoint we're currently travelling to
//and perform the desired behavior based on the flag
void WPConstantRoutine(bot_state_t *bs)
{
	gclient_t *client = g_entities[bs->cur_ps.clientNum].client;
	if (!bs->wpCurrent)
	{
		return;
	}

	if (bs->wpCurrent->flags & WPFLAG_DUCK)
	{ //duck while travelling to this point
		bs->duckTime = level.time + 100;
	}

#ifndef FORCEJUMP_INSTANTMETHOD
	if (bs->wpCurrent->flags & WPFLAG_JUMP)
	{ //jump while travelling to this point
		float heightDif = (bs->wpCurrent->origin[2] - bs->origin[2]+16);

		if (bs->origin[2]+16 >= bs->wpCurrent->origin[2])
		{ //don't need to jump, we're already higher than this point
			heightDif = 0;
		}
		if (heightDif > 128 && bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))
		{// Jetpacker.. Jetpack ON!
			client->jetPackOn = qtrue;
				client->ps.pm_type = PM_JETPACK;
				bs->cur_ps.eFlags |= EF_JETPACK;
			bs->cur_ps.eFlags |= EF_JETPACK_ACTIVE;
			bs->cur_ps.eFlags |= EF_JETPACK_FLAMING;
			bs->jumpHoldTime = ((bs->forceJumpChargeTime - level.time)/2) + level.time;
		}

		if (heightDif > 40 && (bs->cur_ps.fd.forcePowersKnown & (1 << FP_LEVITATION)) && (bs->cur_ps.fd.forceJumpCharge < (forceJumpStrength[bs->cur_ps.fd.forcePowerLevel[FP_LEVITATION]]-100) || bs->cur_ps.groundEntityNum == ENTITYNUM_NONE))
		{ //alright, let's jump
			bs->forceJumpChargeTime = level.time + 1000;
			if (bs->cur_ps.groundEntityNum != ENTITYNUM_NONE && bs->jumpPrep < (level.time-300))
			{
				bs->jumpPrep = level.time + 700;
			}
			bs->beStill = level.time + 300;
			bs->jumpTime = 0;

			if (bs->wpSeenTime < (level.time + 600))
			{
				bs->wpSeenTime = level.time + 600;
			}
		}
		else if (heightDif > 64 && !(bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK)) &&
			!(bs->cur_ps.fd.forcePowersKnown & (1 << FP_LEVITATION)))
		{
			int reverse = !bs->wpDirection;
			int otherIndex = bs->wpCurrent->index + (reverse ? -1 : 1);
			if (BotCanEnterWaypoint(bs, otherIndex, reverse)) {
				bs->wpDirection = reverse;
				bs->wpCurrent = gWPArray[otherIndex];
				BotCommitToWaypoint(bs, otherIndex);
			}
			return;
		}
	}
#endif

	if (bs->wpCurrent->forceJumpTo)
	{
#ifdef FORCEJUMP_INSTANTMETHOD
		if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))
		{
			client->jetPackOn = qtrue;
				client->ps.pm_type = PM_JETPACK;
				bs->cur_ps.eFlags |= EF_JETPACK;
			bs->cur_ps.eFlags |= EF_JETPACK_ACTIVE;
			bs->cur_ps.eFlags |= EF_JETPACK_FLAMING;
			bs->jumpHoldTime = ((bs->forceJumpChargeTime - level.time)/2) + level.time;
		}
		if (bs->origin[2]+16 < bs->wpCurrent->origin[2])
		{
			bs->jumpTime = level.time + 100;
		}
#else
		float heightDif = (bs->wpCurrent->origin[2] - bs->origin[2]+16);

		if (bs->origin[2]+16 >= bs->wpCurrent->origin[2])
		{ //then why exactly would we be force jumping?
			heightDif = 0;
		}

		if (bs->cur_ps.fd.forceJumpCharge < (forceJumpStrength[bs->cur_ps.fd.forcePowerLevel[FP_LEVITATION]]-100))
		{
			bs->forceJumpChargeTime = level.time + 200;
		}
#endif
	}
}

//check if our ctf state is to guard the base
qboolean BotCTFGuardDuty(bot_state_t *bs)
{
	if (g_gametype.integer != GT_CTF &&
		g_gametype.integer != GT_CTY)
	{
		return qfalse;
	}

	if (bs->ctfState == CTFSTATE_DEFENDER)
	{
		return qtrue;
	}

	return qfalse;
}

//when we reach the waypoint we are travelling to,
//this function will be called. We will perform any
//checks for flags on the current wp and activate
//any "touch" events based on that.
void WPTouchRoutine(bot_state_t *bs)
{
	
	if ( !bs ) {
		return;
	}
int lastNum;
	gclient_t *client;

	if ( !bs )
	{
		return;
	}

	client = g_entities[bs->cur_ps.clientNum].client;

	if (!bs->wpCurrent)
	{
		return;
	}

	bs->wpTravelTime = level.time + 10000;
	botRouteProgress_t *progress = &botRouteProgress[bs->client];
	if (!progress->lastReachedPlusOne ||
		(progress->lastReachedPlusOne != bs->wpCurrent->index + 1 &&
		 DistanceSquared(progress->reachedOrigin, g_entities[bs->client].client->ps.origin) >= 16.0f * 16.0f)) {
		progress->stalledMS = progress->observedPlusOne = 0;
		progress->searching = qfalse;
		VectorCopy(g_entities[bs->client].client->ps.origin, progress->reachedOrigin);
	}
	progress->lastReachedPlusOne = bs->wpCurrent->index + 1;
	if (progress->localGoal && progress->goalPlusOne == progress->lastReachedPlusOne)
		progress->goalPlusOne = progress->localVisitUntil = 0;

	if (bs->wpCurrent->flags & WPFLAG_NOMOVEFUNC)
	{ //don't try to use any nearby map objects for a little while
		bs->noUseTime = level.time + 4000;
	}

#ifdef FORCEJUMP_INSTANTMETHOD
	if ((bs->wpCurrent->flags & WPFLAG_JUMP) && bs->wpCurrent->forceJumpTo)
	{ //jump if we're flagged to but not if this indicates a force jump point. Force jumping is
	  //handled elsewhere.
		if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))
		{
			client->jetPackOn = qtrue;
				client->ps.pm_type = PM_JETPACK;
				bs->cur_ps.eFlags |= EF_JETPACK;
			bs->cur_ps.eFlags |= EF_JETPACK_ACTIVE;
			bs->cur_ps.eFlags |= EF_JETPACK_FLAMING;
			bs->jumpHoldTime = ((bs->forceJumpChargeTime - level.time)/2) + level.time;
		}
		bs->jumpTime = level.time + 100;
	}
#else
	if ((bs->wpCurrent->flags & WPFLAG_JUMP) && !bs->wpCurrent->forceJumpTo)
	{ //jump if we're flagged to but not if this indicates a force jump point. Force jumping is
	  //handled elsewhere.
		if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))
		{
			client->jetPackOn = qtrue;
				client->ps.pm_type = PM_JETPACK;
				bs->cur_ps.eFlags |= EF_JETPACK;
			bs->cur_ps.eFlags |= EF_JETPACK_ACTIVE;
			bs->cur_ps.eFlags |= EF_JETPACK_FLAMING;
			bs->jumpHoldTime = ((bs->forceJumpChargeTime - level.time)/2) + level.time;
		}
		bs->jumpTime = level.time + 100;
	}
#endif

	if (bs->isCamper && bot_camp.integer && !(bs && bs->settings.botType == BOT_TAB) && (BotIsAChickenWuss(bs) || BotCTFGuardDuty(bs) || bs->isCamper == 2) && ((bs->wpCurrent->flags & WPFLAG_SNIPEORCAMP) || (bs->wpCurrent->flags & WPFLAG_SNIPEORCAMPSTAND)) &&
		bs->cur_ps.weapon != WP_SABER && bs->cur_ps.weapon != WP_MELEE && bs->cur_ps.weapon != WP_STUN_BATON)
	{ //if we're a camper and a chicken then camp
		if (bs->wpDirection)
		{
			lastNum = bs->wpCurrent->index+1;
		}
		else
		{
			lastNum = bs->wpCurrent->index-1;
		}

		if (lastNum >= 0 && lastNum < gWPNum && gWPArray[lastNum] && gWPArray[lastNum]->inuse && bs->isCamping < level.time)
		{
			bs->isCamping = level.time + rand()%15000 + 30000;
			bs->wpCamping = bs->wpCurrent;
			bs->wpCampingTo = gWPArray[lastNum];

			if (bs->wpCurrent->flags & WPFLAG_SNIPEORCAMPSTAND)
			{
				bs->campStanding = qtrue;
			}
			else
			{
				bs->campStanding = qfalse;
			}
		}

	}
	else if ((bs->cur_ps.weapon == WP_SABER  || bs->cur_ps.weapon == WP_STUN_BATON || bs->cur_ps.weapon == WP_MELEE) &&
		bs->isCamping > level.time)
	{ //don't snipe/camp with a melee weapon, that would be silly
		bs->isCamping = 0;
		bs->wpCampingTo = NULL;
		bs->wpCamping = NULL;
	}

	if (bs->wpDestination)
	{
		if (bs->wpCurrent->index == bs->wpDestination->index)
		{
			bs->wpDestination = NULL;

			if (bs->runningLikeASissy)
			{ //this obviously means we're scared and running, so we'll want to keep our navigational priorities less delayed
				bs->destinationGrabTime = level.time + 500;
			}
			else
			{
				bs->destinationGrabTime = level.time + 3500;
			}
		}
		//[NewGametypes][EnhanceImpliment]
		//else if (g_gametype.integer != GT_SCENARIO)
		else
		//[/NewGametypes]
		{
			CheckForShorterRoutes(bs, bs->wpCurrent->index);
		}
	}
}

//could also slowly lerp toward, but for now
//just copying straight over.
void MoveTowardIdealAngles(bot_state_t *bs)
{
	//[PlayerClasses][EnhanceImpliment]
	/*
	if (mod_classes.integer == 2 
		&& classnumber[bs->entitynum] != GCLASS_FORCEMASTER
		&& classnumber[bs->entitynum] != GCLASS_JEDI 
		&& !bs->currentEnemy 
		&& bs->wpCurrent )
	{// Non-Jedi should never combat move unless attacking in scenario...
		vec3_t a, ang;

		VectorSubtract(gWPArray[bs->wpCurrent->index]->origin, g_entities[bs->entitynum].r.currentOrigin, a);
		vectoangles(a, ang);

		VectorCopy(ang, bs->goalAngles);
	}
	*/
	//[/PlayerClasses]

	VectorCopy(bs->goalAngles, bs->ideal_viewangles);
}

#define BOT_STRAFE_AVOIDANCE

#ifdef BOT_STRAFE_AVOIDANCE
#define STRAFEAROUND_RIGHT			1
#define STRAFEAROUND_LEFT			2

//do some trace checks for strafing to get an idea of where we
//are and if we should move to avoid obstacles.
int BotTrace_Strafe(bot_state_t *bs, vec3_t traceto)
{
	vec3_t playerMins = {-15, -15, /*DEFAULT_MINS_2*/-8};
	vec3_t playerMaxs = {15, 15, DEFAULT_MAXS_2};
	vec3_t from, to;
	vec3_t dirAng, dirDif;
	vec3_t forward, right;
	trace_t tr;

	if (bs->cur_ps.groundEntityNum == ENTITYNUM_NONE)
	{ //don't do this in the air, it can be.. dangerous.
		return 0;
	}

	VectorSubtract(traceto, bs->origin, dirAng);
	VectorNormalize(dirAng);
	vectoangles(dirAng, dirAng);

	if (AngleDifference(bs->viewangles[YAW], dirAng[YAW]) > 60 ||
		AngleDifference(bs->viewangles[YAW], dirAng[YAW]) < -60)
	{ //If we aren't facing the direction we're going here, then we've got enough excuse to be too stupid to strafe around anyway
		return 0;
	}

	VectorCopy(bs->origin, from);
	VectorCopy(traceto, to);

	VectorSubtract(to, from, dirDif);
	VectorNormalize(dirDif);
	vectoangles(dirDif, dirDif);

	AngleVectors(dirDif, forward, 0, 0);

	to[0] = from[0] + forward[0]*32;
	to[1] = from[1] + forward[1]*32;
	to[2] = from[2] + forward[2]*32;

	trap_Trace(&tr, from, playerMins, playerMaxs, to, bs->client, MASK_PLAYERSOLID);

	if (tr.fraction == 1)
	{
		return 0;
	}
	if (tr.entityNum >= 0 && tr.entityNum < ENTITYNUM_WORLD &&
		g_entities[tr.entityNum].client && g_entities[tr.entityNum].health > 0 &&
		BotCrowdOwnsGroundMove(bs, bs->jumpTime > level.time ||
			bs->jumpHoldTime > level.time || bs->forceJumping > level.time)) {
		// The shared solver follows and clears live traffic after all input
		// is composed. A legacy side action here rotates its route intent
		// before it sees the queue and fans a single file into a blocked gate.
		return 0;
	}

	AngleVectors(dirAng, 0, right, 0);

	from[0] += right[0]*32;
	from[1] += right[1]*32;
	from[2] += right[2]*16;

	to[0] += right[0]*32;
	to[1] += right[1]*32;
	to[2] += right[2]*32;

	trap_Trace(&tr, from, playerMins, playerMaxs, to, bs->client, MASK_PLAYERSOLID);

	if (tr.fraction == 1)
	{
		return STRAFEAROUND_RIGHT;
	}

	from[0] -= right[0]*64;
	from[1] -= right[1]*64;
	from[2] -= right[2]*64;

	to[0] -= right[0]*64;
	to[1] -= right[1]*64;
	to[2] -= right[2]*64;

	trap_Trace(&tr, from, playerMins, playerMaxs, to, bs->client, MASK_PLAYERSOLID);

	if (tr.fraction == 1)
	{
		return STRAFEAROUND_LEFT;
	}

	return 0;
}
#endif

//Similar to the trace check, but we want to trace to see
//if there's anything we can jump over.
int BotTrace_Jump(bot_state_t *bs, vec3_t traceto)
{
	vec3_t mins, maxs, a, fwd, traceto_mod, tracefrom_mod;
	trace_t tr;
	int orTr;

	VectorSubtract(traceto, bs->origin, a);
	vectoangles(a, a);

	AngleVectors(a, fwd, NULL, NULL);

	traceto_mod[0] = bs->origin[0] + fwd[0]*4;
	traceto_mod[1] = bs->origin[1] + fwd[1]*4;
	traceto_mod[2] = bs->origin[2] + fwd[2]*4;

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = -18;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 32;

	trap_Trace(&tr, bs->origin, mins, maxs, traceto_mod, bs->client, MASK_PLAYERSOLID);

	if (tr.fraction == 1)
	{
		return 0;
	}

	orTr = tr.entityNum;
	if (orTr >= 0 && orTr < ENTITYNUM_WORLD && g_entities[orTr].client &&
		g_entities[orTr].health > 0)
		return 0;
	if (orTr == ENTITYNUM_WORLD && !(tr.contents & CONTENTS_BOTCLIP) &&
		g_entities[bs->client].client->ps.groundEntityNum == ENTITYNUM_WORLD) {
		vec3_t travel = {fwd[0], fwd[1], 0};
		trace_t obstruction;
		if (VectorNormalize(travel) > 0.0f &&
			(G_FindCrowdStepWithTrace(&g_entities[bs->client], travel, 32, STEPSIZE * 2, &obstruction) ||
			 (obstruction.entityNum >= 0 && obstruction.entityNum < ENTITYNUM_WORLD &&
			  g_entities[obstruction.entityNum].client && g_entities[obstruction.entityNum].health > 0)))
			return 0;
		// Ordinary risers are walked. A live actor hidden behind a riser is
		// queued traffic, not a jump target. Taller world obstacles retain
		// the existing headroom/landing policy below and in the final guard.
	}

	VectorCopy(bs->origin, tracefrom_mod);

	tracefrom_mod[2] += 41;
	traceto_mod[2] += 41;

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = 0;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 8;

	trap_Trace(&tr, tracefrom_mod, mins, maxs, traceto_mod, bs->client, MASK_PLAYERSOLID);

	if (tr.fraction == 1)
	{
		return 1;
	}

	return 0;
}

//And yet another check to duck under any obstacles.
int BotTrace_Duck(bot_state_t *bs, vec3_t traceto)
{
	vec3_t mins, maxs, a, fwd, traceto_mod, tracefrom_mod;
	trace_t tr;

	VectorSubtract(traceto, bs->origin, a);
	vectoangles(a, a);

	AngleVectors(a, fwd, NULL, NULL);

	traceto_mod[0] = bs->origin[0] + fwd[0]*4;
	traceto_mod[1] = bs->origin[1] + fwd[1]*4;
	traceto_mod[2] = bs->origin[2] + fwd[2]*4;

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = -23;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 8;

	trap_Trace(&tr, bs->origin, mins, maxs, traceto_mod, bs->client, MASK_PLAYERSOLID);

	if (tr.fraction != 1)
	{
		return 0;
	}

	VectorCopy(bs->origin, tracefrom_mod);

	tracefrom_mod[2] += 31;//33;
	traceto_mod[2] += 31;//33;

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = 0;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 32;

	trap_Trace(&tr, tracefrom_mod, mins, maxs, traceto_mod, bs->client, MASK_PLAYERSOLID);

	if (tr.fraction != 1)
	{
		return 1;
	}

	return 0;
}


//[BotTweaks]
static gentity_t *BotJediMasterEntity(void);
//[/BotTweaks]

//[JediMasterBotAI]
static qboolean Bot_JediMasterAIEnabled(void)
{
	return (g_gametype.integer == GT_JEDIMASTER && g_jediMasterBotAI.integer);
}

static qboolean Bot_JediMasterShouldIgnoreNonMaster(bot_state_t *bs, gentity_t *en, float dist)
{
	if (!Bot_JediMasterAIEnabled() || !bs || !en || !en->client)
	{
		return qfalse;
	}

	if (bs->cur_ps.isJediMaster || en->client->ps.isJediMaster || !BotJediMasterEntity())
	{
		return qfalse;
	}

	// Non-master bots should keep pressure on the Master.  Still allow retaliation
	// or very close self-defense so they do not ignore immediate threats.
	if ((bs->lastHurt && bs->lastHurt == en) || (bs->revengeEnemy && bs->revengeEnemy == en))
	{
		return qfalse;
	}

	return (dist > 256.0f);
}

static qboolean Bot_JediMasterShouldAvoidChase(bot_state_t *bs, gentity_t *en, float dist)
{
	if (!Bot_JediMasterAIEnabled() || !bs || !en || !en->client || !bs->cur_ps.isJediMaster)
	{
		return qfalse;
	}

	// The Master should survive and force enemies to come to him instead of
	// chasing distant, unrelated targets across the map.
	if ((bs->lastHurt && bs->lastHurt == en) || (bs->revengeEnemy && bs->revengeEnemy == en))
	{
		return qfalse;
	}

	if (g_entities[bs->client].health > 0 && g_entities[bs->client].health < 60)
	{
		return (dist > 384.0f);
	}

	return (dist > 768.0f);
}
//[/JediMasterBotAI]

//[BotTargetDiversity]
static qboolean Bot_TargetDiversityApplies(void)
{
	if (!g_botTargetDiversity.integer)
	{
		return qfalse;
	}

	// Duel and Power Duel have tightly controlled opponent selection. Do not let
	// general target-diversity logic redirect bots away from their assigned duel enemy.
	if (g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL)
	{
		return qfalse;
	}

	return qtrue;
}

static int botAttackersByClient[MAX_CLIENTS];
static int botAttackersCacheTime = -1;

/*
 * OBP R70 shared team/objective snapshot.
 *
 * Target diversity already walks the 64 client slots at most once per server
 * frame.  Piggy-back team intelligence on that exact walk instead of adding
 * separate CTF/Siege scans for every bot.  These arrays are local AI caches;
 * bot_state_t, playerState_t and network structures are untouched.
 */
static int botR70TeamClientCount[2];
static int botR70TeamBotCount[2];
static int botR70CTFRoleCount[2][CTFSTATE_MAXCTFSTATES];
static int botR70FlagCarrierPlusOne[2];
static int botR70SiegeRoleCount[2][SIEGESTATE_MAXSIEGESTATES];
static int botR70SiegeObjectiveAssignments[2][MAX_GENTITIES];
static int botJediMasterPlusOne;

static void BotResetObjectiveCaches(void)
{
	botAttackersCacheTime = -1;
	botJediMasterPlusOne = 0;
	botHolocronCacheTime = -1;
	botHolocronCount = 0;
	memset(botObjectiveEntityPlusOne, 0, sizeof(botObjectiveEntityPlusOne));
	memset(botObjectiveWaypoint, 0, sizeof(botObjectiveWaypoint));
	memset(botCTFRoleUpdateTime, 0, sizeof(botCTFRoleUpdateTime));
	memset(botR70CTFRoleSignature, 0, sizeof(botR70CTFRoleSignature));
	memset(botTeamRoleUpdateTime, 0, sizeof(botTeamRoleUpdateTime));
}

static int BotR70_TeamSlot(int team)
{
    if (team == TEAM_RED)
    {
        return 0;
    }
    if (team == TEAM_BLUE)
    {
        return 1;
    }
    return -1;
}

static int Bot_AttackTargetForDiversity(int botClient)
{
	if (botClient < 0 || botClient >= MAX_CLIENTS || !botstates[botClient] || !botstates[botClient]->inuse)
	{
		return -1;
	}

	if (botstates[botClient]->currentEnemy)
	{
		const int target = botstates[botClient]->currentEnemy->s.number;
		if (target >= 0 && target < MAX_CLIENTS)
		{
			return target;
		}
	}

	if (botLastEnemyTarget[botClient] >= 0 && botLastEnemyTarget[botClient] < MAX_CLIENTS &&
		botLastEnemyTargetTime[botClient] > 0 && botLastEnemyTargetTime[botClient] > level.time - 3000)
	{
		return botLastEnemyTarget[botClient];
	}

	return -1;
}

static void Bot_RebuildAttackersCache(void)
{
	int i;

	if (botAttackersCacheTime == level.time)
	{
		return;
	}

	memset(botAttackersByClient, 0, sizeof(botAttackersByClient));
	memset(botR70TeamClientCount, 0, sizeof(botR70TeamClientCount));
	memset(botR70TeamBotCount, 0, sizeof(botR70TeamBotCount));
	memset(botR70CTFRoleCount, 0, sizeof(botR70CTFRoleCount));
	memset(botR70FlagCarrierPlusOne, 0, sizeof(botR70FlagCarrierPlusOne));
	memset(botR70SiegeRoleCount, 0, sizeof(botR70SiegeRoleCount));
	memset(botR70SiegeObjectiveAssignments, 0, sizeof(botR70SiegeObjectiveAssignments));
	botJediMasterPlusOne = 0;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		gentity_t *ent = &g_entities[i];
		bot_state_t *bst = botstates[i];
		int slot = -1;
		const int target = Bot_AttackTargetForDiversity(i);

		if (target >= 0)
		{
			botAttackersByClient[target]++;
		}

		if (!ent->inuse || !ent->client || ent->client->pers.connected != CON_CONNECTED ||
			ent->client->sess.sessionTeam == TEAM_SPECTATOR)
		{
			continue;
		}
		if (ent->health > 0 && ent->client->ps.isJediMaster)
		{
			botJediMasterPlusOne = i + 1;
		}

		slot = BotR70_TeamSlot(ent->client->sess.sessionTeam);
		if (slot < 0)
		{
			continue;
		}

		botR70TeamClientCount[slot]++;

		/* Cache which teammate currently carries the enemy flag/Ysalamiri. */
		if ((slot == 0 && ent->client->ps.powerups[PW_BLUEFLAG]) ||
			(slot == 1 && ent->client->ps.powerups[PW_REDFLAG]))
		{
			botR70FlagCarrierPlusOne[slot] = i + 1;
		}

		if (!bst || !bst->inuse)
		{
			continue;
		}

		botR70TeamBotCount[slot]++;
		if (bst->ctfState >= CTFSTATE_NONE && bst->ctfState < CTFSTATE_MAXCTFSTATES)
		{
			botR70CTFRoleCount[slot][bst->ctfState]++;
		}
		if (bst->siegeState >= SIEGESTATE_NONE && bst->siegeState < SIEGESTATE_MAXSIEGESTATES)
		{
			botR70SiegeRoleCount[slot][bst->siegeState]++;
		}

		if (bst->wpDestination &&
			(bst->wpDestination->flags & (WPFLAG_SIEGE_REBELOBJ | WPFLAG_SIEGE_IMPERIALOBJ)) &&
			bst->wpDestination->associated_entity >= 0 &&
			bst->wpDestination->associated_entity < MAX_GENTITIES)
		{
			botR70SiegeObjectiveAssignments[slot][bst->wpDestination->associated_entity]++;
		}
	}

	botAttackersCacheTime = level.time;
}

static gentity_t *BotJediMasterEntity(void)
{
	gentity_t *master;
	Bot_RebuildAttackersCache();
	if (!botJediMasterPlusOne)
	{
		return NULL;
	}
	master = &g_entities[botJediMasterPlusOne - 1];
	return master->inuse && master->client && master->health > 0 &&
		master->client->pers.connected == CON_CONNECTED && master->client->ps.isJediMaster &&
		master->client->sess.sessionTeam != TEAM_SPECTATOR ? master : NULL;
}

static int Bot_NumBotsAttackingClient(int clientNum, int ignoreBot)
{
	int count;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return 0;
	}

	// The old implementation rescanned every bot for every candidate considered
	// by every bot.  At 50 bots that turns target diversity into an effectively
	// cubic hot path.  Build the 64-entry occupancy table once per server frame.
	Bot_RebuildAttackersCache();
	count = botAttackersByClient[clientNum];

	if (ignoreBot >= 0 && ignoreBot < MAX_CLIENTS &&
		Bot_AttackTargetForDiversity(ignoreBot) == clientNum && count > 0)
	{
		count--;
	}

	return count;
}

static qboolean Bot_IsHighPriorityObjectiveTarget(bot_state_t *bs, gentity_t *en)
{
	if (!bs || !en || !en->client)
	{
		return qfalse;
	}

	if (en->client->ps.isJediMaster)
	{
		return qtrue;
	}

	if (en->client->ps.powerups[PW_REDFLAG] || en->client->ps.powerups[PW_BLUEFLAG])
	{
		return qtrue;
	}

	if (bs->lastHurt && bs->lastHurt == en)
	{
		return qtrue;
	}

	return qfalse;
}

static float Bot_TargetDiversityDistanceAdjustment(bot_state_t *bs, gentity_t *en, float dist)
{
	float adjust = 0.0f;
	int attackers;
	int rounds;

	if (!Bot_TargetDiversityApplies() || !bs || !en || !en->client || en->s.number < 0 || en->s.number >= MAX_CLIENTS)
	{
		return 0.0f;
	}

	// Objective/threat targets must remain high priority. Diversity should polish
	// ordinary combat selection, not break CTF/CTY/JediMaster/Siege-like objectives.
	if (Bot_IsHighPriorityObjectiveTarget(bs, en))
	{
		return 0.0f;
	}

	attackers = Bot_NumBotsAttackingClient(en->s.number, bs->client);
	if (attackers > 0)
	{
		adjust += (float)attackers * 220.0f;

		/*
		 * OBP R67: once an ordinary target already has several bots committed,
		 * spread additional bots more aggressively.  This reuses the existing
		 * once-per-server-frame occupancy cache, so it adds no client scan.
		 */
		if (attackers > 2)
		{
			adjust += (float)(attackers - 2) * 180.0f;
		}
	}

	// Avoid repeatedly tunneling the same target when other valid enemies exist.
	if (bs->client >= 0 && bs->client < MAX_CLIENTS && botLastEnemyTarget[bs->client] == en->s.number &&
		botLastEnemyTargetTime[bs->client] > 0 &&
		botLastEnemyTargetTime[bs->client] > level.time - 8000)
	{
		adjust += 180.0f;
	}

	// Do not waste attacks on newly spawn-protected players if alternatives exist.
	if (G_HasSpawnProtection(en))
	{
		adjust += 1200.0f;
	}

	// Mildly pressure the score leader in non-objective free/team fights.
	if (en->client->ps.persistant[PERS_SCORE] > 0)
	{
		rounds = en->client->ps.persistant[PERS_SCORE];
		if (rounds > 30)
		{
			rounds = 30;
		}
		adjust -= (float)rounds * 8.0f;
	}

	// Do not let a very distant target win only from score bias.
	if (dist > 1600.0f && adjust < 0.0f)
	{
		adjust *= 0.25f;
	}

	return adjust;
}

static float Bot_TargetDiversityThreatAdjustment(bot_state_t *bs, gentity_t *en, float dist)
{
	return -Bot_TargetDiversityDistanceAdjustment(bs, en, dist);
}

/*
 * OBP R67: default bots used to rank every visible ordinary client almost
 * entirely by distance.  Use information already present on the candidate to
 * recognize urgent threats/objectives without adding PVS, LOS, hearing or
 * client-list work.  The returned value is a virtual distance bonus.
 */
static qboolean BotR67_IsUrgentTarget(bot_state_t *bs, gentity_t *en)
{
	if (!bs || !en || !en->client)
	{
		return qfalse;
	}

	if (en->client->ps.isJediMaster ||
		en->client->ps.powerups[PW_REDFLAG] ||
		en->client->ps.powerups[PW_BLUEFLAG])
	{
		return qtrue;
	}

	if (bs->client >= 0 && bs->client < MAX_CLIENTS &&
		bs->lastHurt == en && botLastHurtTime[bs->client] > level.time - 1600)
	{
		return qtrue;
	}

	return qfalse;
}

static float BotR67_DefaultTargetPriorityBonus(bot_state_t *bs, gentity_t *en, float dist)
{
	float bonus = 0.0f;

	if (!bs || !en || !en->client)
	{
		return 0.0f;
	}

	if (en->client->ps.isJediMaster)
	{
		bonus += 1200.0f;
	}

	if (en->client->ps.powerups[PW_REDFLAG] || en->client->ps.powerups[PW_BLUEFLAG])
	{
		bonus += 700.0f;
	}

	if (bs->client >= 0 && bs->client < MAX_CLIENTS &&
		bs->lastHurt == en && botLastHurtTime[bs->client] > level.time - 1600)
	{
		bonus += 500.0f;
	}

	if (bs->revengeEnemy == en)
	{
		bonus += 220.0f;
	}

	if (dist < 900.0f &&
		(en->client->ps.weaponTime > 0 ||
		 (en->client->ps.eFlags & (EF_FIRING | EF_ALT_FIRING))))
	{
		bonus += 140.0f;
	}

	if (en->health > 0 && en->health < 50)
	{
		bonus += (50.0f - (float)en->health) * 2.0f;
	}

	return bonus;
}

/*
 * OBP R70 team-objective threat priority.  This runs only after a candidate has
 * already passed the existing sensory/PVS/LOS gates.  It performs no client
 * scan and no trace: CTF escort/defence uses the shared per-frame carrier cache,
 * while Siege defence uses the bot's already-selected objective waypoint.
 */
static qboolean BotR70_IsTeamUrgentThreat(bot_state_t *bs, gentity_t *en)
{
	int slot;
	int carrierNum;
	wpobject_t *ownFlag = NULL;

	if (!bs || !en || !en->client || bs->client < 0 || bs->client >= MAX_CLIENTS)
	{
		return qfalse;
	}

	if (g_gametype.integer == GT_CTF || g_gametype.integer == GT_CTY)
	{
		slot = BotR70_TeamSlot(g_entities[bs->client].client->sess.sessionTeam);
		if (slot < 0)
		{
			return qfalse;
		}

		Bot_RebuildAttackersCache();

		if (bs->ctfState == CTFSTATE_GUARDCARRIER)
		{
			carrierNum = botR70FlagCarrierPlusOne[slot] - 1;
			if (carrierNum >= 0 && carrierNum < MAX_CLIENTS && g_entities[carrierNum].client &&
				DistanceSquared(en->client->ps.origin, g_entities[carrierNum].client->ps.origin) <= (384.0f * 384.0f))
			{
				return qtrue;
			}
		}
		else if (bs->ctfState == CTFSTATE_DEFENDER)
		{
			ownFlag = (slot == 0) ? flagRed : flagBlue;
			if (ownFlag && DistanceSquared(en->client->ps.origin, ownFlag->origin) <= (512.0f * 512.0f))
			{
				return qtrue;
			}
		}
	}
	else if (g_gametype.integer == GT_SIEGE && bs->siegeState == SIEGESTATE_DEFENDER &&
		bs->wpDestination && (bs->wpDestination->flags & (WPFLAG_SIEGE_REBELOBJ | WPFLAG_SIEGE_IMPERIALOBJ)))
	{
		if (DistanceSquared(en->client->ps.origin, bs->wpDestination->origin) <= (512.0f * 512.0f))
		{
			return qtrue;
		}
	}

	return qfalse;
}

static float BotR70_TeamObjectivePriorityBonus(bot_state_t *bs, gentity_t *en)
{
	float bonus = 0.0f;
	int slot;
	int carrierNum;
	wpobject_t *ownFlag = NULL;

	if (!bs || !en || !en->client || bs->client < 0 || bs->client >= MAX_CLIENTS)
	{
		return 0.0f;
	}

	if (g_gametype.integer == GT_CTF || g_gametype.integer == GT_CTY)
	{
		slot = BotR70_TeamSlot(g_entities[bs->client].client->sess.sessionTeam);
		if (slot < 0)
		{
			return 0.0f;
		}

		Bot_RebuildAttackersCache();

		if (bs->ctfState == CTFSTATE_GUARDCARRIER)
		{
			carrierNum = botR70FlagCarrierPlusOne[slot] - 1;
			if (carrierNum >= 0 && carrierNum < MAX_CLIENTS && g_entities[carrierNum].client)
			{
				float carrierThreatDist = Distance(en->client->ps.origin, g_entities[carrierNum].client->ps.origin);
				if (carrierThreatDist < 768.0f)
				{
					bonus += 760.0f - carrierThreatDist * 0.55f;
				}
			}
		}
		else if (bs->ctfState == CTFSTATE_DEFENDER)
		{
			ownFlag = (slot == 0) ? flagRed : flagBlue;
			if (ownFlag)
			{
				float flagThreatDist = Distance(en->client->ps.origin, ownFlag->origin);
				if (flagThreatDist < 1024.0f)
				{
					bonus += 680.0f - flagThreatDist * 0.45f;
				}
			}
		}
	}
	else if (g_gametype.integer == GT_SIEGE && bs->siegeState == SIEGESTATE_DEFENDER &&
		bs->wpDestination && (bs->wpDestination->flags & (WPFLAG_SIEGE_REBELOBJ | WPFLAG_SIEGE_IMPERIALOBJ)))
	{
		float objectiveThreatDist = Distance(en->client->ps.origin, bs->wpDestination->origin);
		if (objectiveThreatDist < 1024.0f)
		{
			bonus += 620.0f - objectiveThreatDist * 0.40f;
		}
	}

	return bonus;
}
/*
 * OBP R71 local fireteam priority.  Candidate visibility has already been
 * established by the normal perception pipeline before this bonus is used.
 * We consult only the cached nearby mate, its bot state, and the existing R67
 * per-frame attacker occupancy table.
 */
static float BotR71_SquadTargetPriorityBonus(bot_state_t *bs, gentity_t *en)
{
    gentity_t *mate;
    bot_state_t *mateBs;
    int mateNum;
    int attackers;
    float bonus = 0.0f;

    if (!bs || !en || !en->client || !BG_IsTeamGametype(g_gametype.integer) ||
        en->s.number < 0 || en->s.number >= MAX_CLIENTS ||
        Bot_IsHighPriorityObjectiveTarget(bs, en))
    {
        return 0.0f;
    }

    // Do not force a new scan from target scoring.  It consumes the staggered
    // R69/R71 teammate snapshot when available.
    mate = BotR71_GetCombatMate(bs, qfalse);
    if (!mate)
        return 0.0f;

    mateNum = mate->s.number;
    if (mateNum < 0 || mateNum >= MAX_CLIENTS)
        return 0.0f;
    mateBs = botstates[mateNum];
    if (!mateBs || !mateBs->inuse)
        return 0.0f;

    attackers = Bot_NumBotsAttackingClient(en->s.number, bs->client);

    // Encourage a two-bot fireteam, but stop before this becomes a dogpile.
    if (mateBs->currentEnemy == en && attackers <= 1)
        bonus += 220.0f;

    // Cover a nearby squadmate that was just hit by this candidate.
    if (mateBs->lastHurt == en && botLastHurtTime[mateNum] > level.time - 1500 &&
        attackers <= 2)
    {
        bonus += 300.0f;
    }

    return bonus;
}

//[/BotTargetDiversity]

//check of the potential enemy is a valid one
static int BotPassEnemyChecksForActor(bot_state_t *bs, gentity_t *target, gentity_t *en)
{
	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS || !en || !en->inuse)
	{ //shouldn't happen
		return 0;
	}

	if (!en->client )
	{ //not a client, don't care about him
		return 0;
	}
	
	if (en->client && en->client->ps.powerups[PW_CLOAKED])
	{ //not a client, don't care about him
			if(!(en->client->ps.eFlags & EF_FIRING) && !(en->client->ps.eFlags & EF_ALT_FIRING))
			{
				return 0;
			}		
	}
	
	if (en->client && (level.clients[bs->client].blindingTime > level.time || level.clients[bs->client].flashTime > level.time))
	{ //not a client, don't care about him
			if(!(en->client->ps.eFlags & EF_FIRING) && !(en->client->ps.eFlags & EF_ALT_FIRING))
			{
				return 0;
			}		
	}
	
	if (target->health < 1)
	{ //he's already dead
		return 0;
	}

	if (!target->takedamage)
	{ //a client that can't take damage?
		return 0;
	}

	// A holstered saber does not make an otherwise valid enemy neutral.
	// Private-duel isolation is checked below; accepting an actual challenge
	// is handled separately, without exempting opponents in objective modes.

	if (bs->doingFallback &&
		(gLevelFlags & LEVELFLAG_IGNOREINFALLBACK))
	{ //we screwed up in our nav routines somewhere and we've reverted to a fallback state to
		//try to get back on the trail. If the level specifies to ignore enemies in this state,
		//then ignore them.
		return 0;
	}

	if (en->client->ps.pm_type == PM_INTERMISSION ||
		en->client->ps.pm_type == PM_SPECTATOR ||
		(en->client->sess.sessionTeam == TEAM_SPECTATOR &&
		 !(target != en && en->NPC && BG_IsCooperativeGametype(g_gametype.integer))))
	{ //don't attack spectators
		return 0;
	}

	
	//[BotTweaks] UNIQUEFIXME - wha?
	//if (!en->client->pers.connected && !en->NPC)
	if (en->client->pers.connected != CON_CONNECTED && en->s.eType != ET_NPC)
	//[/BotTweaks] UNIQUEFIXME - wha?
	{ //a "zombie" client?
		return 0;
	}

	if (!target->s.solid)
	{ //shouldn't happen
		return 0;
	}

	if (g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL)
	{
		// Arena duels are between active player slots, not incidental map NPCs.
		if (target->s.number < 0 || target->s.number >= level.maxclients)
		{
			return 0;
		}
		if (g_gametype.integer == GT_POWERDUEL &&
			(g_entities[bs->client].client->sess.duelTeam == DUELTEAM_FREE ||
			 en->client->sess.duelTeam == DUELTEAM_FREE))
		{
			return 0;
		}
	}

	if (bs->client == en->s.number)
	{ //don't attack yourself
		return 0;
	}

	if (OnSameTeam(&g_entities[bs->client], en))
	{ //don't attack teammates
		return 0;
	}
	
	
		//[BotTweaks] UNIQUEFIXME - wha?
	//if (en->NPC)
	//	return 1;
	//[/BotTweaks] UNIQUEFIXME - wha?

	if (en->s.number < MAX_CLIENTS && BotMindTricked(bs->client, en->s.number))
	{
		if (bs->currentEnemy && bs->currentEnemy->s.number == target->s.number)
		{ //if mindtricked by this enemy, then be less "aware" of them, even though
			//we know they're there.
			vec3_t vs;
			float vLen = 0;

			VectorSubtract(bs->origin, en->client->ps.origin, vs);
			vLen = VectorLength(vs);

			if (vLen > 64 /*&& (level.time - en->client->dangerTime) > 150*/)
			{
				return 0;
			}
		}
	}

	if (en->client->ps.duelInProgress && en->client->ps.duelIndex != bs->client)
	{ //don't attack duelists unless you're dueling them
		return 0;
	}

	if (bs->cur_ps.duelInProgress && en->s.number != bs->cur_ps.duelIndex)
	{ //ditto, the other way around
		return 0;
	}

	//[BotTweaks]
	//bots should attack other players if the JM saber has been dropped in the jedimaster gametype.
	if (g_gametype.integer == GT_JEDIMASTER && !en->client->ps.isJediMaster && !bs->cur_ps.isJediMaster && BotJediMasterEntity())
	//if (g_gametype.integer == GT_JEDIMASTER && !en->client->ps.isJediMaster && !bs->cur_ps.isJediMaster)
	//[/BotTweaks]
	{ //rules for attacking non-JM in JM mode
		vec3_t vs;
		float vLen = 0;

		if (!g_friendlyFire.integer)
		{ //can't harm non-JM in JM mode if FF is off
			return 0;
		}

		VectorSubtract(bs->origin, en->client->ps.origin, vs);
		vLen = VectorLength(vs);

		if (vLen > 350)
		{
			return 0;
		}
	}

	return 1;
}

int PassStandardEnemyChecks(bot_state_t *bs, gentity_t *en)
{
	int seat;
	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS || !en || !en->inuse || !en->client)
		return 0;
	if (!G_IsVehicleEntity(en))
		return BotPassEnemyChecksForActor(bs, en, en);
	if (en->flags & FL_NOTARGET) return 0;
	if (en->client->ps.powerups[PW_CLOAKED] &&
		!(en->client->ps.eFlags & (EF_FIRING | EF_ALT_FIRING))) return 0;
	/* Check the hull's physical targetability, but use each rider for team,
	 * cloak, spectator, private-duel, mind-trick and Jedi Master rules. Riders
	 * can be nonsolid/invulnerable while aboard; the target hull must not be. */
	for (seat = 0; seat <= VEH_MAX_PASSENGERS; ++seat)
	{
		gentity_t *occupant = G_VehicleOccupant(en, seat);
		if (occupant && G_ValidEnemy(&g_entities[bs->client], occupant) &&
			BotPassEnemyChecksForActor(bs, en, occupant))
			return 1;
	}
	return 0;
}


//Notifies the bot that he has taken damage from "attacker".
void BotDamageNotification(gclient_t *bot, gentity_t *attacker)
{
	bot_state_t *bs;
	bot_state_t *bs_a;
	int i;

	if (!bot || !attacker || !attacker->client)
	{
		return;
	}

	if (!BotAI_IsValidClientIndex(bot->ps.clientNum))
	{ //an NPC or invalid client state.. do nothing for them.
		return;
	}
	if (OnSameTeam(&g_entities[bot->ps.clientNum], attacker))
	{
		return;
	}

	

	bs_a = BotAI_GetState(attacker->s.number);

	if (bs_a)
	{ //if the client attacking us is a bot as well
		bs_a->lastAttacked = &g_entities[bot->ps.clientNum];
		i = 0;

		while (i < MAX_CLIENTS)
		{
			if (botstates[i] &&
				i != bs_a->client &&
				botstates[i]->lastAttacked == &g_entities[bot->ps.clientNum])
			{
				botstates[i]->lastAttacked = NULL;
			}

			i++;
		}
	}
	else //got attacked by a real client, so no one gets rights to lastAttacked
	{
		i = 0;

		while (i < MAX_CLIENTS)
		{
			if (botstates[i] &&
				botstates[i]->lastAttacked == &g_entities[bot->ps.clientNum])
			{
				botstates[i]->lastAttacked = NULL;
			}

			i++;
		}
	}

	bs = BotAI_GetState(bot->ps.clientNum);

	if (!bs)
	{
		return;
	}

	bs->lastHurt = attacker;
	// Record time separately; lastHurt is a pointer.
	if (bs->client >= 0 && bs->client < MAX_CLIENTS)
	{
		botLastHurtTime[bs->client] = level.time;
	}

	if (bs->currentEnemy)
	{
		qboolean keepCurrentEnemy = qtrue;

		/*
		 * OBP R64: damage is free, authoritative threat information.  Do not
		 * blindly ignore the attacker just because a previous target is cached.
		 * Keep visible/objective targets stable, but immediately reconsider an
		 * invalid or currently unseen ordinary target.  No PVS/LOS scan is added.
		 */
		if (!PassStandardEnemyChecks(bs, bs->currentEnemy))
		{
			keepCurrentEnemy = qfalse;
		}
		else if (!bs->frame_Enemy_Vis &&
			!Bot_IsHighPriorityObjectiveTarget(bs, bs->currentEnemy))
		{
			keepCurrentEnemy = qfalse;
		}
		else if (bs->frame_Enemy_Vis &&
			!Bot_IsHighPriorityObjectiveTarget(bs, bs->currentEnemy) &&
			PassStandardEnemyChecks(bs, attacker))
		{
			float currentDist = Distance(bs->origin, bs->currentEnemy->client->ps.origin);
			float attackerDist = Distance(bs->origin, attacker->client->ps.origin);

			/* A very close attacker is a more immediate threat than a distant target. */
			if (attackerDist < 384.0f && currentDist > 768.0f)
			{
				keepCurrentEnemy = qfalse;
			}
		}

		if (keepCurrentEnemy)
		{
			return;
		}
	}

	if (!PassStandardEnemyChecks(bs, attacker))
	{ //the person that hurt us is not a valid enemy
		return;
	}

	if (PassLovedOneCheck(bs, attacker))
	{ //the person that hurt us is the one we love!
		bs->currentEnemy = attacker;
		bs->enemySeenTime = level.time + ENEMY_FORGET_MS;
	}
}

//perform cheap "hearing" checks based on the event catching
//system
int BotCanHear(bot_state_t *bs, gentity_t *en, float endist)
{
	float minlen;

	if (!en || !en->client)
	{
		return 0;
	}

	// gBotEventTracker is client-indexed; NPC entity numbers are out of range
	if (en->s.number >= MAX_CLIENTS)
	{
		return 0;
	}

	if (en && en->client && en->client->ps.otherSoundTime > level.time)
	{ //they made a noise in recent time
		minlen = en->client->ps.otherSoundLen;
		goto checkStep;
	}

	if (en && en->client && en->client->ps.footstepTime > level.time)
	{ //they made a footstep
		minlen = 256;
		goto checkStep;
	}

	if (gBotEventTracker[en->s.number].eventTime < level.time)
	{ //no recent events to check
		return 0;
	}

	switch(gBotEventTracker[en->s.number].events[gBotEventTracker[en->s.number].eventSequence & (MAX_PS_EVENTS-1)])
	{ //did the last event contain a sound?
	case EV_GLOBAL_SOUND:
		minlen = 256;
		break;
	case EV_FIRE_WEAPON:
	//[NewWeapons][EnhancedImpliment]
	//case EV_FIRE_WEAPON2:
	//[/NewWeapons]
	case EV_ALT_FIRE:
	case EV_SABER_ATTACK:
		minlen = 512;
		break;
	case EV_STEP_4:
	case EV_STEP_8:
	case EV_STEP_12:
	case EV_STEP_16:
	case EV_FOOTSTEP:
	case EV_FOOTSTEP_METAL:
	case EV_FOOTWADE:
		minlen = 256;
		break;
	case EV_JUMP:
	case EV_ROLL:
		minlen = 256;
		break;
	default:
		minlen = 999999;
		break;
	}
checkStep:
	if (en->s.number < MAX_CLIENTS && BotMindTricked(bs->client, en->s.number))
	{ //if mindtricked by this person, cut down on the minlen so they can't "hear" as well
		minlen /= 4;
	}

	if (endist <= minlen)
	{ //we heard it
		return 1;
	}

	return 0;
}

//check for new events
void UpdateEventTracker(void)
{
	int i;

	i = 0;

	while (i < MAX_CLIENTS)
	{
		if (gBotEventTracker[i].eventSequence != level.clients[i].ps.eventSequence)
		{ //updated event
			gBotEventTracker[i].eventSequence = level.clients[i].ps.eventSequence;
			gBotEventTracker[i].events[0] = level.clients[i].ps.events[0];
			gBotEventTracker[i].events[1] = level.clients[i].ps.events[1];
			gBotEventTracker[i].eventTime = level.time + 0.5;
		}

		i++;
	}
}

//check if said angles are within our fov
int InFieldOfVision(vec3_t viewangles, float fov, vec3_t angles)
{
	int i;
	float diff, angle;

	for (i = 0; i < 2; i++)
	{
		angle = AngleMod(viewangles[i]);
		angles[i] = AngleMod(angles[i]);
		diff = angles[i] - angle;
		if (angles[i] > angle)
		{
			if (diff > 180.0)
			{
				diff -= 360.0;
			}
		}
		else
		{
			if (diff < -180.0)
			{
				diff += 360.0;
			}
		}
		if (diff > 0)
		{
			if (diff > fov * 0.5)
			{
				return 0;
			}
		}
		else
		{
			if (diff < -fov * 0.5)
			{
				return 0;
			}
		}
	}
	return 1;
}

//We cannot hurt the ones we love. Unless of course this
//function says we can.
int PassLovedOneCheck(bot_state_t *bs, gentity_t *ent)
{
	int i;
	bot_state_t *loved;

	// Safety: This function only applies to bot-vs-bot relationships.
	// It is sometimes called with NPC entities (e.g. when bots are attacked by NPCs),
	// and botstates[] is only sized for MAX_CLIENTS.
	if (!ent || ent->s.number < 0 || ent->s.number >= MAX_CLIENTS)
	{
		return 1;
	}

	if (!bs->lovednum)
	{
		return 1;
	}

	if (g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL|| g_gametype.integer == GT_FFA)
	{ //There is no love in 1-on-1
		return 1;
	}

	i = 0;

	if (!BotAI_GetState(ent->s.number))
	{ //not a bot
		return 1;
	}

	if (!bot_attachments.integer)
	{
		return 1;
	}

	loved = BotAI_GetState(ent->s.number);

	while (i < bs->lovednum)
	{
		if (strcmp(level.clients[loved->client].pers.netname, bs->loved[i].name) == 0)
		{
			if (!IsTeamplay() && bs->loved[i].level < 2)
			{ //if FFA and level of love is not greater than 1, just don't care
				return 1;
			}
			else if (IsTeamplay() && !OnSameTeam(&g_entities[bs->client], &g_entities[loved->client]) && bs->loved[i].level < 2)
			{ //is teamplay, but not on same team and level < 2
				return 1;
			}
			else
			{
				return 0;
			}
		}

		i++;
	}

	return 1;
}

//[BotTweaks]
//moved this up so we can use it earlier in PassStandardEnemyChecks to make the bots attack other players while there isn't
//a jedimaster in the JM gametype.
//qboolean G_ThereIsAMaster(void);
//[/BotTweaks]

//standard check to find a new enemy.
int ScanForEnemies(bot_state_t *bs)
{
    vec3_t a;
    float distcheck;
    float closest;
    int bestindex;
    int i;
    float hasEnemyDist = 0.0f;
    float adjustedDist = 0.0f;
    qboolean noAttackNonJM = qfalse;
    qboolean ctfCarrierAvoidChase = qfalse;
    int ctfCarrierOwnFlag = 0;
    float ctfCarrierThreatRadius = 512.0f;

    // Style scoring (only used for non-default bot types)
    float bestScore = -999999.0f;

    closest = 999999.0f;
    bestindex = -1;
    i = 0;

    if (bs->currentEnemy && bs->frame_Enemy_Vis)
    {
        /*
         * OBP R64: only apply the classic 128-unit target-switch hysteresis while
         * the current target is still visible.  Keeping the old distance gate
         * after LOS is lost makes BOT_DEFAULT ignore a clearly visible replacement
         * target simply because the hidden/stale target used to be closer.
         *
         * This does not add any scans or traces; it only changes how the result of
         * the existing CPU-safe scan is ranked.
         */
        hasEnemyDist = bs->frame_Enemy_Len;
    }

    if (bs->currentEnemy && bs->currentEnemy->client && bs->currentEnemy->client->ps.isJediMaster)
    { // The Jedi Master must die.
        return -1;
    }

    if (g_gametype.integer == GT_JEDIMASTER)
    {
        if (BotJediMasterEntity() && !bs->cur_ps.isJediMaster)
        {
            if (!g_friendlyFire.integer)
            {
                noAttackNonJM = qtrue;
            }
            else
            {
                closest = 128.0f; // only get mad if people get close enough or hurt you
            }
        }
    }

    if (((g_ctfBotCarrierAI.integer && g_gametype.integer == GT_CTF) ||
         (g_ctyBotCarrierAI.integer && g_gametype.integer == GT_CTY)) &&
        bs->client >= 0 && bs->client < MAX_CLIENTS && g_entities[bs->client].client)
    {
        if (g_entities[bs->client].client->sess.sessionTeam == TEAM_RED &&
            bs->cur_ps.powerups[PW_BLUEFLAG])
        {
            ctfCarrierAvoidChase = qtrue;
            ctfCarrierOwnFlag = PW_REDFLAG;
        }
        else if (g_entities[bs->client].client->sess.sessionTeam == TEAM_BLUE &&
            bs->cur_ps.powerups[PW_REDFLAG])
        {
            ctfCarrierAvoidChase = qtrue;
            ctfCarrierOwnFlag = PW_BLUEFLAG;
        }

        if (ctfCarrierAvoidChase && g_entities[bs->client].health > 0 &&
            g_entities[bs->client].health < 50)
        {
            ctfCarrierThreatRadius = 384.0f;
        }
    }

    while (i < MAX_CLIENTS)
    {
        gentity_t *candidate = &g_entities[i];
        float candidateDist;
        qboolean mindTricked;

        if (i == bs->client || !candidate->client ||
            OnSameTeam(&g_entities[bs->client], candidate) ||
            !PassStandardEnemyChecks(bs, candidate) ||
            !PassLovedOneCheck(bs, candidate))
        {
            i++;
            continue;
        }

        VectorSubtract(candidate->client->ps.origin, bs->eye, a);
        candidateDist = VectorLength(a);
        distcheck = candidateDist;

        // CTF/CTY carriers should get home instead of chasing every visible enemy.
        // This is a cheap rejection, so do it before any PVS/LOS work.
        if (ctfCarrierAvoidChase && candidateDist > ctfCarrierThreatRadius &&
            (!ctfCarrierOwnFlag || !candidate->client->ps.powerups[ctfCarrierOwnFlag]))
        {
            i++;
            continue;
        }

        vectoangles(a, a);

        if (candidate->client->ps.isJediMaster)
        {
            // Preserve classic targeting/hearing priority for the Jedi Master.
            distcheck = 1.0f;
        }

        // OBP R55: cheap perception tests come before PVS/LOS. With 64 clients,
        // silent enemies outside the bot's FOV must not consume visibility work.
        mindTricked = BotMindTricked(bs->client, i);
        if (!((InFieldOfVision(bs->viewangles, 90, a) && !mindTricked) ||
            BotCanHear(bs, candidate, distcheck)))
        {
            i++;
            continue;
        }


        // Keep the existing Jedi Master chase policy, but only evaluate it for a
        // candidate that passed the cheap sensory gate and PVS. Use real distance.
        if (Bot_JediMasterShouldIgnoreNonMaster(bs, candidate, candidateDist) ||
            Bot_JediMasterShouldAvoidChase(bs, candidate, candidateDist))
        {
            i++;
            continue;
        }


        // Preserve classic behaviour for BOT_DEFAULT
        if (bs->settings.botType == BOT_DEFAULT)
        {
            qboolean urgentTarget = BotR67_IsUrgentTarget(bs, candidate) ||
                BotR70_IsTeamUrgentThreat(bs, candidate);
            float priorityBonus = BotR67_DefaultTargetPriorityBonus(bs, candidate, distcheck) +
                BotR70_TeamObjectivePriorityBonus(bs, candidate) +
                BotR71_SquadTargetPriorityBonus(bs, candidate);

            adjustedDist = distcheck +
                Bot_TargetDiversityDistanceAdjustment(bs, candidate, distcheck) -
                priorityBonus;

            if (adjustedDist < closest &&
                (!mindTricked || distcheck < 256.0f || level.time - candidate->client->dangerTime < 100) &&
                (!hasEnemyDist || urgentTarget || adjustedDist < hasEnemyDist - 128.0f) &&
                (!noAttackNonJM || candidate->client->ps.isJediMaster) &&
                BotPVSCheck(candidate->client->ps.origin, bs->eye) &&
                OrgVisible(bs->eye, candidate->client->ps.origin, -1))
            {
                closest = adjustedDist;
                bestindex = i;
            }
        }
        else
        {
            // Non-default: threat scoring
            float threat = 0.0f;
            int curEnemyNum = (bs->currentEnemy ? bs->currentEnemy->s.number : -1);

            // Base: closer is better, but not the only factor
            threat += (1400.0f - distcheck);

            // Don't ignore the Jedi Master
            if (candidate->client->ps.isJediMaster)
                threat += 3000.0f;

            // Objective pressure: flag carrier is high priority
            if (candidate->client->ps.powerups[PW_REDFLAG] || candidate->client->ps.powerups[PW_BLUEFLAG])
                threat += 1400.0f;

            // Retaliation / threat memory
            if (bs->lastHurt && bs->lastHurt->s.number == i)
                threat += 650.0f;
            if (bs->revengeEnemy && bs->revengeEnemy->s.number == i)
                threat += 550.0f;

            // Finish off weak enemies a bit more often
            if (candidate->health > 0)
                threat += (100.0f - (float)candidate->health) * 2.0f;

            // Mild bias to keep current target (reduces flip-flop)
            if (i == curEnemyNum)
                threat += 200.0f;

            // Jedi Master rules: if we are forbidden from attacking non-JM, keep that
            if (noAttackNonJM && !candidate->client->ps.isJediMaster)
                threat -= 999999.0f;

            if (Bot_JediMasterAIEnabled() && bs->cur_ps.isJediMaster &&
                distcheck > 512.0f &&
                !(bs->lastHurt && bs->lastHurt->s.number == i) &&
                !(bs->revengeEnemy && bs->revengeEnemy->s.number == i))
            {
                threat -= 900.0f;
            }

            threat += Bot_TargetDiversityThreatAdjustment(bs, candidate, distcheck);
            threat += BotR70_TeamObjectivePriorityBonus(bs, candidate);
            threat += BotR71_SquadTargetPriorityBonus(bs, candidate);

            // Small hysteresis to avoid rapid switching
            if (threat > bestScore + 60.0f &&
                BotPVSCheck(candidate->client->ps.origin, bs->eye) &&
                OrgVisible(bs->eye, candidate->client->ps.origin, -1))
            {
                bestScore = threat;
                bestindex = i;
                closest = distcheck;
            }
        }

        i++;
    }

    // --- Extended scan: allow bots to consider NPC entities (including vehicles) as enemies ---
    i = MAX_CLIENTS;
    while (i < level.num_entities)
    {
        gentity_t *nent = &g_entities[i];

        if (!nent->inuse || nent->s.eType != ET_NPC || !nent->client)
        {
            i++;
            continue;
        }

        // don't consider self
        if (i == bs->client)
        {
            i++;
            continue;
        }

        // Shared validity checks inspect every live vehicle occupant; a
        // friendly pilot alone must not hide an enemy passenger.
        if (!PassStandardEnemyChecks(bs, nent))
        {
            i++;
            continue;
        }

        // NOTE: don't call PassLovedOneCheck/BotCanHear here (they assume client indices).
        VectorSubtract(nent->client->ps.origin, bs->eye, a);
        distcheck = VectorLength(a);
        float score = 1400.0f - distcheck;
        if (ctfCarrierAvoidChase && distcheck > ctfCarrierThreatRadius &&
            (!ctfCarrierOwnFlag || !nent->client->ps.powerups[ctfCarrierOwnFlag]))
        {
            i++;
            continue;
        }
        if (Bot_JediMasterShouldIgnoreNonMaster(bs, nent, distcheck) ||
            Bot_JediMasterShouldAvoidChase(bs, nent, distcheck))
        {
            i++;
            continue;
        }
        if (nent->client->ps.weaponTime > 0 || (nent->client->ps.eFlags & (EF_FIRING | EF_ALT_FIRING)))
            score += 500.0f;
        if (bs->settings.botType == BOT_DEFAULT ? distcheck < closest : score > bestScore)
        {
            vectoangles(a, a);
            if (InFieldOfVision(bs->viewangles, 90, a) && BotPVSCheck(nent->client->ps.origin, bs->eye) &&
                OrgVisible(bs->eye, nent->client->ps.origin, -1))
            {
                if (bs->settings.botType == BOT_DEFAULT)
                    closest = distcheck;
                else
                    bestScore = score;
                bestindex = i;
            }
        }

        i++;
    }

    if (bs->client >= 0 && bs->client < MAX_CLIENTS && bestindex >= 0 && bestindex < MAX_CLIENTS)
    {
        botLastEnemyTarget[bs->client] = bestindex;
        botLastEnemyTargetTime[bs->client] = level.time;
    }

    return bestindex;
}

int WaitingForNow(bot_state_t *bs, vec3_t goalpos)
{ //checks if the bot is doing something along the lines of waiting for an elevator to raise up
	vec3_t xybot, xywp, a;

	if (!bs->wpCurrent)
	{
		return 0;
	}

	if ((int)goalpos[0] != (int)bs->wpCurrent->origin[0] ||
		(int)goalpos[1] != (int)bs->wpCurrent->origin[1] ||
		(int)goalpos[2] != (int)bs->wpCurrent->origin[2])
	{
		return 0;
	}

	VectorCopy(bs->origin, xybot);
	VectorCopy(bs->wpCurrent->origin, xywp);

	xybot[2] = 0;
	xywp[2] = 0;

	VectorSubtract(xybot, xywp, a);

	if (VectorLength(a) < 16 && bs->frame_Waypoint_Len > 100)
	{
		if (CheckForFunc(bs->origin, bs->client))
		{
			return 1; //we're probably standing on an elevator and riding up/down. Or at least we hope so.
		}
	}
	else if (VectorLength(a) < 64 && bs->frame_Waypoint_Len > 64 &&
		CheckForFunc(bs->origin, bs->client))
	{
		bs->noUseTime = level.time + 2000;
	}

	return 0;
}

//get an ideal distance for us to be at in relation to our opponent
//based on our weapon.
int BotGetWeaponRange(bot_state_t *bs)
{
	switch (bs->cur_ps.weapon)
	{
	case WP_STUN_BATON:
		return BWEAPONRANGE_MELEE;			   
	case WP_MELEE:
		return BWEAPONRANGE_MELEE;
	case WP_SABER:
	//[NewWeapons][EnhancedImpliment]
	/*
	case WP_SITH_SCEPTER:
	case WP_TUSKEN_STAFF:
	case WP_NOGHRI_STICK:
	case WP_VIBROBLADE2:
	case WP_FORCE_PIKE:
	case WP_AMPHI_STAFF:
	case WP_VIBROAXE2:
	case WP_SABER6:
	case WP_VIBROAXE:
	case WP_VIBRODAGGER:
	case WP_VIBROBLADE:
	case WP_SITH_SWORD:
	case WP_STAFF1:
	*/
	//[/NewWeapons][/EnhancedImpliment]
		return BWEAPONRANGE_SABER;
	case WP_BRYAR_PISTOL:
		return BWEAPONRANGE_MID;
	case WP_BLASTER:
		return BWEAPONRANGE_MID;
	case WP_DISRUPTOR:
	//[NewWeapons][EnhancedImpliment]
	//case WP_ADV_DISRUPTOR:
		return BWEAPONRANGE_LONG;
	case WP_BOWCASTER:
		   
																		   
  
						  
  
	 
  
		return BWEAPONRANGE_LONG;
  
							
			
	case WP_REPEATER:
		return BWEAPONRANGE_LONG;
	case WP_DEMP2:
		   
																		   
  
		return BWEAPONRANGE_MID;
  
	 
  
						   
  
							
			
	case WP_FLECHETTE:
	   
																		   
  
						  
  
	 
  
		return BWEAPONRANGE_LONG;
  
	case WP_CONCUSSION:
		return BWEAPONRANGE_LONG;							   
	case WP_ROCKET_LAUNCHER:
		return BWEAPONRANGE_LONG;
	case WP_THERMAL:
	//[AotCAI]
																		   
  
		return BWEAPONRANGE_MID;
  
	 
  
						   
  
							
			
	case WP_TRIP_MINE:
																	   
  
						   
  
	 
  
		return BWEAPONRANGE_MID;
  
						   
			

								  
					   
							
									
	case WP_DET_PACK:
		   
																		   
  
		return BWEAPONRANGE_MELEE;
	case WP_BRYAR_OLD:
	 
  
						   
  
		return BWEAPONRANGE_MID;
			
	default:
		return BWEAPONRANGE_MID;
	}
}

//see if we want to run away from the opponent for whatever reason
int BotIsAChickenWuss(bot_state_t *bs)
{
	int bWRange;

	if (gLevelFlags & LEVELFLAG_IMUSTNTRUNAWAY)
	{ //The level says we mustn't run away!
		return 0;
	}

	if (g_gametype.integer == GT_COOPERATIVE)
	{ //"coop" (not really)
		return 0;
	}

	if (Bot_JediMasterAIEnabled() && bs->cur_ps.isJediMaster &&
		g_entities[bs->client].health > 0 && g_entities[bs->client].health < 60)
	{ //A low-health bot Master should value survival instead of overcommitting.
		return 1;
	}

	if (g_gametype.integer == GT_JEDIMASTER && !bs->cur_ps.isJediMaster)
	{ //Then you may know no fear.
		//Well, unless he's strong.
		if (bs->currentEnemy && bs->currentEnemy->client &&
			bs->currentEnemy->client->ps.isJediMaster &&
			bs->currentEnemy->health > 40 &&
			bs->cur_ps.weapon < WP_ROCKET_LAUNCHER)
		{ //explosive weapons are most effective against the Jedi Master
			goto jmPass;
		}
		return 0;
	}

	if (g_gametype.integer == GT_CTF && bs->currentEnemy && bs->currentEnemy->client)
	{
		if (bs->currentEnemy->client->ps.powerups[PW_REDFLAG] ||
			bs->currentEnemy->client->ps.powerups[PW_BLUEFLAG])
		{ //don't be afraid of flag carriers, they must die!
			return 0;
		}
	}

jmPass:
	if (bs->chickenWussCalculationTime > level.time)
	{
		return 2; //don't want to keep going between two points...
	}

	if (bs->cur_ps.fd.forcePowersActive & (1 << FP_RAGE))
	{ //don't run while raging
		return 0;
	}

	if (g_gametype.integer == GT_JEDIMASTER && !bs->cur_ps.isJediMaster)
	{ //be frightened of the jedi master? I guess in this case.
		return 1;
	}

	bs->chickenWussCalculationTime = level.time + MAX_CHICKENWUSS_TIME;

	if (g_entities[bs->client].health < BOT_RUN_HEALTH)
	{ //we're low on health, let's get away
		return 1;
	}

	bWRange = BotGetWeaponRange(bs);

	if (bWRange == BWEAPONRANGE_MELEE || bWRange == BWEAPONRANGE_SABER)
	{
		if (bWRange != BWEAPONRANGE_SABER || !bs->saberSpecialist)
		{ //run away if we're using melee, or if we're using a saber and not a "saber specialist"
			return 1;
		}
	}

//	if (bs->cur_ps.weapon == WP_BRYAR_PISTOL)
//	{ //the bryar is a weak weapon, so just try to find a new one if it's what you're having to use
//		return 1;
//	}

	if (bs->currentEnemy && bs->currentEnemy->client &&
		bs->currentEnemy->client->ps.weapon == WP_SABER &&
		bs->frame_Enemy_Len < 512 && bs->cur_ps.weapon != WP_SABER)
	{ //if close to an enemy with a saber and not using a saber, then try to back off
		return 1;
	}

	if ((level.time-bs->cur_ps.electrifyTime) < 16000)
	{ //lightning is dangerous.
		return 1;
	}

	//didn't run, reset the timer
	bs->chickenWussCalculationTime = 0;

	return 0;
}

//look for "bad things". bad things include detpacks, thermal detonators,
//and other dangerous explodey items.
gentity_t *GetNearestBadThing(bot_state_t *bs)
{
	int i = 0;
	float glen;
	vec3_t hold;
	int bestindex = 0;
	float bestdist = 800; //if not within a radius of 800, it's no threat anyway
	int foundindex = 0;
	float factor = 0;
	gentity_t *ent;
	trace_t tr;

	while (i < level.num_entities)
	{
		ent = &g_entities[i];

		if ( (ent &&
			!ent->client &&
			ent->inuse &&
			ent->damage &&
			/*(ent->s.weapon == WP_THERMAL || ent->s.weapon == WP_FLECHETTE)*/
			ent->s.weapon &&
			ent->splashDamage) ||
			(ent &&
			ent->genericValue5 == 1000 &&
			ent->inuse &&
			ent->health > 0 &&
			ent->genericValue3 != bs->client &&
			g_entities[ent->genericValue3].client && !OnSameTeam(&g_entities[bs->client], &g_entities[ent->genericValue3])) )
		{ //try to escape from anything with a non-0 s.weapon and non-0 damage. This hopefully only means dangerous projectiles.
		  //Or a sentry gun if bolt_Head == 1000. This is a terrible hack, yes.
			VectorSubtract(bs->origin, ent->r.currentOrigin, hold);
			glen = VectorLength(hold);

			if (ent->s.weapon != WP_THERMAL && ent->s.weapon != WP_FLECHETTE &&
				//[NewWeapons][EnhancedImpliment]
				//ent->s.weapon != WP_DET_PACK && ent->s.weapon != WP_TRIP_MINE && ent->s.weapon != WP_TRIP_MINE_2)
				ent->s.weapon != WP_DET_PACK && ent->s.weapon != WP_TRIP_MINE)
				//[/NewWeapons][EnhancedImpliment]
			{
				factor = 0.5;

				if (ent->s.weapon && glen <= 256 && bs->settings.skill > 2)
				{ //it's a projectile so push it away
					bs->doForcePush = level.time + 700;
					//G_Printf("PUSH PROJECTILE\n");
				}
			}
			else
			{
				factor = 1;
			}

			if (ent->s.weapon == WP_ROCKET_LAUNCHER &&
				(ent->r.ownerNum == bs->client ||
				(ent->r.ownerNum > 0 && ent->r.ownerNum < MAX_CLIENTS &&
				g_entities[ent->r.ownerNum].client && OnSameTeam(&g_entities[bs->client], &g_entities[ent->r.ownerNum]))) )
			{ //don't be afraid of your own rockets or your teammates' rockets
				factor = 0;
			}

			if (ent->s.weapon == WP_DET_PACK &&
				(ent->r.ownerNum == bs->client ||
				(ent->r.ownerNum > 0 && ent->r.ownerNum < MAX_CLIENTS &&
				g_entities[ent->r.ownerNum].client && OnSameTeam(&g_entities[bs->client], &g_entities[ent->r.ownerNum]))) )
			{ //don't be afraid of your own detpacks or your teammates' detpacks
				factor = 0;
			}

			if (ent->s.weapon == WP_TRIP_MINE &&
				(ent->r.ownerNum == bs->client ||
				(ent->r.ownerNum > 0 && ent->r.ownerNum < MAX_CLIENTS &&
				g_entities[ent->r.ownerNum].client && OnSameTeam(&g_entities[bs->client], &g_entities[ent->r.ownerNum]))) )
			{ //don't be afraid of your own trip mines or your teammates' trip mines
				factor = 0;
			}

			if (ent->s.weapon == WP_THERMAL &&
				(ent->r.ownerNum == bs->client ||
				(ent->r.ownerNum > 0 && ent->r.ownerNum < MAX_CLIENTS &&
				g_entities[ent->r.ownerNum].client && OnSameTeam(&g_entities[bs->client], &g_entities[ent->r.ownerNum]))) )
			{ //don't be afraid of your own thermals or your teammates' thermals
				factor = 0;
			}
			if (glen < bestdist*factor && BotPVSCheck(bs->origin, ent->s.pos.trBase))
			{
				trap_Trace(&tr, bs->origin, NULL, NULL, ent->s.pos.trBase, bs->client, MASK_SOLID);

				if (tr.fraction == 1 || tr.entityNum == ent->s.number)
				{
					bestindex = i;
					bestdist = glen;
					foundindex = 1;
				}
			}
		}

		if (ent && !ent->client && ent->inuse && ent->damage && ent->s.weapon && ent->r.ownerNum < MAX_CLIENTS && ent->r.ownerNum >= 0)
		{ //if we're in danger of a projectile belonging to someone and don't have an enemy, set the enemy to them
			gentity_t *projOwner = &g_entities[ent->r.ownerNum];

			if (projOwner && projOwner->inuse && projOwner->client)
			{
				if (!bs->currentEnemy)
				{
					if (PassStandardEnemyChecks(bs, projOwner))
					{
						if (PassLovedOneCheck(bs, projOwner))
						{
							VectorSubtract(bs->origin, ent->r.currentOrigin, hold);
							glen = VectorLength(hold);

							if (glen < 512)
							{
								bs->currentEnemy = projOwner;
								bs->enemySeenTime = level.time + ENEMY_FORGET_MS;
							}
						}
					}
				}
			}
		}

		i++;
	}

	if (foundindex)
	{
		bs->dontGoBack = level.time + 1500;
		return &g_entities[bestindex];
	}
	else
	{
		return NULL;
	}
}

// ---------------------------------------------------------------------------
// OBP R66: cached explosive/projectile awareness.
// GetNearestBadThing() walks level.num_entities and performs PVS/trace work.
// Running it every bot frame is expensive with 64 clients; suppressing it for
// several seconds makes bots oblivious.  Cache the result and rescan on a
// staggered ~140-200 ms cadence instead.  No bot_state_t/network changes.
// ---------------------------------------------------------------------------
static qboolean BotR66_DangerStillRelevant(bot_state_t *bs, gentity_t *ent)
{
	vec3_t delta;

	if (!bs || !ent || !ent->inuse)
	{
		return qfalse;
	}

	if ((!ent->client && ent->damage && ent->s.weapon && ent->splashDamage) ||
		(ent->genericValue5 == 1000 && ent->health > 0))
	{
		VectorSubtract(bs->origin, ent->r.currentOrigin, delta);
		delta[2] = 0.0f;
		return VectorLengthSquared(delta) <= (900.0f * 900.0f);
	}

	return qfalse;
}

static gentity_t *BotR66_GetCachedDanger(bot_state_t *bs, qboolean allowScan)
{
	int clientNum;
	int encoded;
	gentity_t *cached = NULL;

	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS)
	{
		return NULL;
	}

	clientNum = bs->client;
	encoded = botR66DangerEntityPlusOne[clientNum];
	if (encoded > 0)
	{
		int entNum = encoded - 1;
		if (entNum >= 0 && entNum < level.num_entities)
		{
			cached = &g_entities[entNum];
			if (!BotR66_DangerStillRelevant(bs, cached))
			{
				cached = NULL;
				botR66DangerEntityPlusOne[clientNum] = 0;
			}
		}
		else
		{
			botR66DangerEntityPlusOne[clientNum] = 0;
		}
	}

	if (!allowScan || botR66DangerScanNext[clientNum] > level.time)
	{
		return cached;
	}

	// Stagger by client number so all 64 bots do not scan on the same server frame.
	botR66DangerScanNext[clientNum] = level.time + 140 + ((clientNum & 3) * 20);
	cached = GetNearestBadThing(bs);
	botR66DangerEntityPlusOne[clientNum] = cached ? (cached->s.number + 1) : 0;
	return cached;
}

//Keep our CTF priorities on defending our team's flag
int BotDefendFlag(bot_state_t *bs)
{
	wpobject_t *flagPoint;
	vec3_t a;

	if (level.clients[bs->client].sess.sessionTeam == TEAM_RED)
	{
		flagPoint = flagRed;
	}
	else if (level.clients[bs->client].sess.sessionTeam == TEAM_BLUE)
	{
		flagPoint = flagBlue;
	}
	else
	{
		return 0;
	}

	if (!flagPoint)
	{
		return 0;
	}

	VectorSubtract(bs->origin, flagPoint->origin, a);

	if (VectorLength(a) > BASE_GUARD_DISTANCE)
	{
		bs->wpDestination = flagPoint;
	}

	return 1;
}

//Keep our CTF priorities on getting the other team's flag
int BotGetEnemyFlag(bot_state_t *bs)
{
	wpobject_t *flagPoint;

	if (level.clients[bs->client].sess.sessionTeam == TEAM_RED)
	{
		flagPoint = flagBlue;
	}
	else if (level.clients[bs->client].sess.sessionTeam == TEAM_BLUE)
	{
		flagPoint = flagRed;
	}
	else
	{
		return 0;
	}

	if (!flagPoint)
	{
		return 0;
	}

	bs->wpDestination = flagPoint;

	return 1;
}

//Our team's flag is gone, so try to get it back
int BotGetFlagBack(bot_state_t *bs)
{
	int teamSlot;
	int carrierNum;
	int tempInt = 0;
	gentity_t *ent = NULL;
	gentity_t *ownDroppedFlag = NULL;
	vec3_t usethisvec;

	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS || !g_entities[bs->client].client)
	{
		return 0;
	}

	teamSlot = BotR70_TeamSlot(level.clients[bs->client].sess.sessionTeam);
	if (teamSlot < 0)
	{
		return 0;
	}

	ownDroppedFlag = (teamSlot == 0) ? droppedRedFlag : droppedBlueFlag;

	// Stronger CTF return priority: if our flag is dropped, return it instead
	// of falling back just because no enemy carrier currently has it.
	if (((g_gametype.integer == GT_CTF && g_ctfBotReturnFlagPriority.integer) ||
		(g_gametype.integer == GT_CTY && g_ctyBotReturnPriority.integer)) &&
		ownDroppedFlag && ownDroppedFlag->inuse &&
		(ownDroppedFlag->flags & FL_DROPPED_ITEM) &&
		ownDroppedFlag->classname && strcmp(ownDroppedFlag->classname, "freed") != 0)
	{
		if (bs->wpDestSwitchTime < level.time)
		{
			VectorCopy(ownDroppedFlag->s.pos.trBase, usethisvec);
			tempInt = GetNearestVisibleWP(usethisvec, 0);

			if (tempInt != -1 && bs->wpCurrent && TotalTrailDistance(bs->wpCurrent->index, tempInt, bs) != -1)
			{
				bs->wpDestination = gWPArray[tempInt];
				bs->wpDestSwitchTime = level.time + Q_irand(650, 1500);
			}
		}

		return 1;
	}

	/* OBP R70: the shared per-frame team cache already knows the carrier. */
	Bot_RebuildAttackersCache();
	carrierNum = botR70FlagCarrierPlusOne[1 - teamSlot] - 1;
	if (carrierNum < 0 || carrierNum >= MAX_CLIENTS)
	{
		return 0;
	}

	ent = &g_entities[carrierNum];
	if (!ent->inuse || !ent->client || ent->health <= 0 || OnSameTeam(&g_entities[bs->client], ent))
	{
		return 0;
	}

	if (bs->wpDestSwitchTime < level.time)
	{
		VectorCopy(ent->client->ps.origin, usethisvec);
		tempInt = GetNearestVisibleWP(usethisvec, 0);

		if (tempInt != -1 && bs->wpCurrent && TotalTrailDistance(bs->wpCurrent->index, tempInt, bs) != -1)
		{
			bs->wpDestination = gWPArray[tempInt];
			bs->wpDestSwitchTime = level.time + Q_irand(700, 1600);
		}
	}

	return 1;
}

//Someone else on our team has the enemy flag, so try to get
//to their assistance
int BotGuardFlagCarrier(bot_state_t *bs)
{
	int teamSlot;
	int carrierNum;
	int tempInt = 0;
	int escortSide;
	float escortDistSq;
	gentity_t *carrier = NULL;
	wpobject_t *homePoint = NULL;
	vec3_t usethisvec;
	vec3_t travelDir;
	vec3_t right;

	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS || !g_entities[bs->client].client)
	{
		return 0;
	}

	teamSlot = BotR70_TeamSlot(level.clients[bs->client].sess.sessionTeam);
	if (teamSlot < 0)
	{
		return 0;
	}

	/*
	 * OBP R70: carrier discovery is now O(1) after the same shared client walk
	 * already used by target diversity.  The old escort-specific MAX_CLIENTS
	 * scan plus per-candidate PVS/LOS scan is deliberately removed.
	 */
	Bot_RebuildAttackersCache();
	carrierNum = botR70FlagCarrierPlusOne[teamSlot] - 1;
	if (carrierNum < 0 || carrierNum >= MAX_CLIENTS || carrierNum == bs->client)
	{
		return 0;
	}

	carrier = &g_entities[carrierNum];
	if (!carrier->inuse || !carrier->client || carrier->health <= 0 ||
		!OnSameTeam(&g_entities[bs->client], carrier))
	{
		return 0;
	}

	/*
	 * Do not let an escort abandon the carrier for a stale fight on the other
	 * side of the room/map.  Existing perception will acquire a better threat;
	 * R70's target bonus then strongly favors enemies near the carrier.
	 */
	if (bs->currentEnemy && bs->currentEnemy->client && bs->currentEnemy != bs->lastHurt &&
		DistanceSquared(bs->currentEnemy->client->ps.origin, carrier->client->ps.origin) > (896.0f * 896.0f) &&
		DistanceSquared(bs->currentEnemy->client->ps.origin, bs->origin) > (640.0f * 640.0f))
	{
		bs->currentEnemy = NULL;
		bs->enemySeenTime = 0;
	}

	escortDistSq = DistanceSquared(bs->origin, carrier->client->ps.origin);
	if (bs->wpDestSwitchTime < level.time && (escortDistSq > (224.0f * 224.0f) || !bs->wpDestination))
	{
		VectorCopy(carrier->client->ps.origin, usethisvec);

		/*
		 * Form a small two-lane escort instead of routing every guard directly
		 * onto the carrier's feet.  The offset is relative to the capture route:
		 * slightly behind the carrier and to a deterministic left/right side.
		 */
		homePoint = (teamSlot == 0) ? oFlagRed : oFlagBlue;
		if (!homePoint)
		{
			homePoint = (teamSlot == 0) ? flagRed : flagBlue;
		}
		if (homePoint)
		{
			VectorSubtract(homePoint->origin, carrier->client->ps.origin, travelDir);
			travelDir[2] = 0.0f;
			if (VectorNormalize(travelDir) > 0.001f)
			{
				right[0] = -travelDir[1];
				right[1] = travelDir[0];
				right[2] = 0.0f;
				escortSide = (bs->client & 1) ? 1 : -1;
				VectorMA(usethisvec, -96.0f, travelDir, usethisvec);
				VectorMA(usethisvec, (float)escortSide * 160.0f, right, usethisvec);
			}
		}

		tempInt = GetNearestVisibleWP(usethisvec, 0);
		if (tempInt != -1 && bs->wpCurrent && TotalTrailDistance(bs->wpCurrent->index, tempInt, bs) != -1)
		{
			bs->wpDestination = gWPArray[tempInt];
			bs->wpDestSwitchTime = level.time + 700 + ((bs->client * 53) % 450);
		}
	}

	return 1;
}

//We have the flag, let's get it home.
int BotGetFlagHome(bot_state_t *bs)
{
	wpobject_t *flagPoint;

	if (level.clients[bs->client].sess.sessionTeam == TEAM_RED)
	{
		flagPoint = oFlagRed ? oFlagRed : flagRed;
	}
	else if (level.clients[bs->client].sess.sessionTeam == TEAM_BLUE)
	{
		flagPoint = oFlagBlue ? oFlagBlue : flagBlue;
	}
	else
	{
		return 0;
	}

	if (!flagPoint)
	{
		return 0;
	}

	// A dropped home flag relocates flagRed/flagBlue for retrieval. The enemy
	// objective must still be carried to the original capture area.
	bs->wpDestination = flagPoint;

	return 1;
}

void GetNewFlagPoint(wpobject_t *wp, gentity_t *flagEnt, int team)
{ //get the nearest possible waypoint to the flag since it's not in its original position
	int i = 0;
	vec3_t a, mins, maxs;
	float bestdist;
	float testdist;
	int bestindex = 0;
	int foundindex = 0;
	trace_t tr;

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = -5;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 5;

	VectorSubtract(wp->origin, flagEnt->s.pos.trBase, a);

	bestdist = VectorLength(a);

	if (bestdist <= WP_KEEP_FLAG_DIST)
	{
		trap_Trace(&tr, wp->origin, mins, maxs, flagEnt->s.pos.trBase, flagEnt->s.number, MASK_SOLID);

		if (tr.fraction == 1)
		{ //this point is good
			return;
		}
	}

	while (i < gWPNum)
	{
		VectorSubtract(gWPArray[i]->origin, flagEnt->s.pos.trBase, a);
		testdist = VectorLength(a);

		if (testdist < bestdist)
		{
			trap_Trace(&tr, gWPArray[i]->origin, mins, maxs, flagEnt->s.pos.trBase, flagEnt->s.number, MASK_SOLID);

			if (tr.fraction == 1)
			{
				foundindex = 1;
				bestindex = i;
				bestdist = testdist;
			}
		}

		i++;
	}

	if (foundindex)
	{
		if (team == TEAM_RED)
		{
			flagRed = gWPArray[bestindex];
		}
		else
		{
			flagBlue = gWPArray[bestindex];
		}
	}
}

//See if our CTF state should take priority in our nav routines
int CTFTakesPriority(bot_state_t *bs)
{
	int enemyFlag = 0;
	int enemyHasOurFlag = 0;
	int numOnMyTeam = 0;
	int numAttackers = 0;
	int teamSlot = -1;
	int enemySlot = -1;
	int idleWP;
	int dosw = 0;
	wpobject_t *dest_sw = NULL;
#ifdef BOT_CTF_DEBUG
	vec3_t t;

	G_Printf("CTFSTATE: %s\n", ctfStateNames[bs->ctfState]);
#endif

	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS ||
		(g_gametype.integer != GT_CTF && g_gametype.integer != GT_CTY))
	{
		return 0;
	}

	teamSlot = BotR70_TeamSlot(level.clients[bs->client].sess.sessionTeam);
	if (teamSlot < 0)
	{
		return 0;
	}
	enemySlot = 1 - teamSlot;

	if (level.clients[bs->client].sess.sessionTeam == TEAM_RED)
	{
		enemyFlag = PW_BLUEFLAG;
	}
	else
	{
		enemyFlag = PW_REDFLAG;
	}

	if (!bs->cur_ps.powerups[enemyFlag] && bs->cur_ps.weapon == WP_BRYAR_PISTOL &&
		(level.time - bs->lastDeadTime) < BOT_MAX_WEAPON_GATHER_TIME)
	{ //get the nearest weapon laying around base before heading off for battle
		idleWP = GetBestIdleGoal(bs);

		if (idleWP != -1 && gWPArray[idleWP] && gWPArray[idleWP]->inuse)
		{
			if (bs->wpDestSwitchTime < level.time)
			{
				bs->wpDestination = gWPArray[idleWP];
			}
			return 1;
		}
	}
	else if (!bs->cur_ps.powerups[enemyFlag] && bs->cur_ps.weapon == WP_BRYAR_PISTOL &&
		(level.time - bs->lastDeadTime) < BOT_MAX_WEAPON_CHASE_CTF &&
		bs->wpDestination && bs->wpDestination->weight)
	{
		dest_sw = bs->wpDestination;
		dosw = 1;
	}


	if (!flagRed || !flagBlue ||
		!flagRed->inuse || !flagBlue->inuse ||
		!eFlagRed || !eFlagBlue)
	{
		return 0;
	}

#ifdef BOT_CTF_DEBUG
	VectorCopy(flagRed->origin, t);
	t[2] += 128;
	G_TestLine(flagRed->origin, t, 0x0000ff, 500);

	VectorCopy(flagBlue->origin, t);
	t[2] += 128;
	G_TestLine(flagBlue->origin, t, 0x0000ff, 500);
#endif

	if (droppedRedFlag && (droppedRedFlag->flags & FL_DROPPED_ITEM))
	{
		GetNewFlagPoint(flagRed, droppedRedFlag, TEAM_RED);
	}
	else
	{
		flagRed = oFlagRed;
	}

	if (droppedBlueFlag && (droppedBlueFlag->flags & FL_DROPPED_ITEM))
	{
		GetNewFlagPoint(flagBlue, droppedBlueFlag, TEAM_BLUE);
	}
	else
	{
		flagBlue = oFlagBlue;
	}

	if (!bs->ctfState && !(((g_gametype.integer == GT_CTF && g_ctfBotCarrierAI.integer) ||
		(g_gametype.integer == GT_CTY && g_ctyBotCarrierAI.integer)) &&
		bs->cur_ps.powerups[enemyFlag]))
	{
		return 0;
	}

	/*
	 * OBP R70: CTF state no longer performs a MAX_CLIENTS walk for every bot.
	 * Counts are team-scoped (the old code mixed enemy bot roles into our own
	 * attacker/defender totals) and come from the shared once-per-frame cache.
	 */
	Bot_RebuildAttackersCache();
	enemyHasOurFlag = (botR70FlagCarrierPlusOne[enemySlot] != 0);
	numOnMyTeam = botR70TeamClientCount[teamSlot];
	numAttackers = botR70CTFRoleCount[teamSlot][CTFSTATE_ATTACKER] +
		botR70CTFRoleCount[teamSlot][CTFSTATE_RETRIEVAL] +
		(botR70TeamClientCount[teamSlot] - botR70TeamBotCount[teamSlot]);

	if (bs->cur_ps.powerups[enemyFlag])
	{
		if ((g_gametype.integer == GT_CTF && g_ctfBotCarrierAI.integer) ||
			(g_gametype.integer == GT_CTY && g_ctyBotCarrierAI.integer))
		{
			// The carrier's first job is to get home.  If our objective is missing,
			// BotGetFlagHome will keep the carrier near the capture area instead
			// of sending them wandering after unrelated fights.
			bs->ctfState = CTFSTATE_GETFLAGHOME;
		}
		else if ((numOnMyTeam < 2 || !numAttackers) && enemyHasOurFlag)
		{
			bs->ctfState = CTFSTATE_RETRIEVAL;
		}
		else
		{
			bs->ctfState = CTFSTATE_GETFLAGHOME;
		}
	}
	else if (bs->ctfState == CTFSTATE_GETFLAGHOME)
	{
		bs->ctfState = 0;
	}

	if (bs->state_Forced)
	{
		bs->ctfState = bs->state_Forced;
	}

	if (bs->ctfState == CTFSTATE_DEFENDER)
	{
		if (BotDefendFlag(bs))
		{
			goto success;
		}
	}

	if (bs->ctfState == CTFSTATE_ATTACKER)
	{
		if (BotGetEnemyFlag(bs))
		{
			goto success;
		}
	}

	if (bs->ctfState == CTFSTATE_RETRIEVAL)
	{
		if (BotGetFlagBack(bs))
		{
			goto success;
		}
		else
		{ //can't find anyone on another team being a carrier, so ignore this priority
			bs->ctfState = 0;
		}
	}

	if (bs->ctfState == CTFSTATE_GUARDCARRIER)
	{
		if (BotGuardFlagCarrier(bs))
		{
			goto success;
		}
		else
		{ //can't find anyone on our team being a carrier, so ignore this priority
			bs->ctfState = 0;
		}
	}

	if (bs->ctfState == CTFSTATE_GETFLAGHOME)
	{
		if (BotGetFlagHome(bs))
		{
			goto success;
		}
	}

	return 0;

success:
	if (dosw)
	{ //allow ctf code to run, but if after a particular item then keep going after it
		bs->wpDestination = dest_sw;
	}

	return 1;
}


//RACC - Solid visual trace with two ignores
int EntityVisibleBox(vec3_t org1, vec3_t mins, vec3_t maxs, vec3_t org2, int ignore, int ignore2)
{
	trace_t tr;

	trap_Trace(&tr, org1, mins, maxs, org2, ignore, MASK_SOLID);

	if (tr.fraction == 1 && !tr.startsolid && !tr.allsolid)
	{
		return 1;
	}
	else if (tr.entityNum != ENTITYNUM_NONE && tr.entityNum == ignore2)
	{
		return 1;
	}

	return 0;
}

static qboolean Siege_ObjectiveIsUsableForBot(gentity_t *goalent)
{
	if (!goalent || !goalent->inuse || !goalent->use)
	{
		return qfalse;
	}

	if (goalent->side == SIEGETEAM_TEAM1 || goalent->side == SIEGETEAM_TEAM2)
	{
		if (goalent->objective > 0 && G_SiegeGetCompletionStatus(goalent->side, goalent->objective))
		{
			return qfalse;
		}
	}

	return qtrue;
}

static int Siege_FindClosestObjectiveWP(bot_state_t *bs, int flag)
{
	int i = 0;
	int bestindex = -1;
	int teamSlot;
	float testdistance = 0;
	float testscore = 0;
	float bestscore = 999999999.9f;
	gentity_t *goalent;
	vec3_t a;

	/* R70 objective load is collected in the existing once-per-frame client cache. */
	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS || !g_entities[bs->client].client)
	{
		return -1;
	}
	teamSlot = BotR70_TeamSlot(g_entities[bs->client].client->sess.sessionTeam);
	if (teamSlot < 0)
	{
		return -1;
	}
	Bot_RebuildAttackersCache();

	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse && (gWPArray[i]->flags & flag) &&
			gWPArray[i]->associated_entity >= 0 && gWPArray[i]->associated_entity < MAX_GENTITIES &&
			gWPArray[i]->associated_entity != ENTITYNUM_NONE)
		{
			int objectiveLoad;
			goalent = &g_entities[gWPArray[i]->associated_entity];

			if (Siege_ObjectiveIsUsableForBot(goalent))
			{
				VectorSubtract(gWPArray[i]->origin, bs->origin, a);
				testdistance = VectorLength(a);
				objectiveLoad = botR70SiegeObjectiveAssignments[teamSlot][goalent->s.number];

				/* Do not charge this bot for the objective it is already holding. */
				if (bs->wpDestination && bs->wpDestination->associated_entity == goalent->s.number && objectiveLoad > 0)
				{
					objectiveLoad--;
				}

				/*
				 * Distance remains primary, but each already-committed bot adds a
				 * moderate virtual distance.  Parallel Siege goals therefore spread
				 * naturally instead of the whole team selecting the same nearest brush.
				 */
				testscore = testdistance + (float)objectiveLoad * 420.0f +
					(float)(((bs->client * 37) + (goalent->s.number * 17)) & 63);

				if (testscore < bestscore)
				{
					bestscore = testscore;
					bestindex = i;
				}
			}
		}

		i++;
	}

	return bestindex;
}

static void BotR70_SetSiegeObjectiveDestination(bot_state_t *bs, int wpIndex)
{
	int oldGoal = -1;
	int newGoal = -1;
	int teamSlot;

	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS || !g_entities[bs->client].client ||
		wpIndex < 0 || wpIndex >= gWPNum || !gWPArray[wpIndex])
	{
		return;
	}

	teamSlot = BotR70_TeamSlot(g_entities[bs->client].client->sess.sessionTeam);
	if (teamSlot < 0)
	{
		bs->wpDestination = gWPArray[wpIndex];
		return;
	}

	Bot_RebuildAttackersCache();
	if (bs->wpDestination && bs->wpDestination->associated_entity >= 0 &&
		bs->wpDestination->associated_entity < MAX_GENTITIES)
	{
		oldGoal = bs->wpDestination->associated_entity;
	}
	if (gWPArray[wpIndex]->associated_entity >= 0 && gWPArray[wpIndex]->associated_entity < MAX_GENTITIES)
	{
		newGoal = gWPArray[wpIndex]->associated_entity;
	}

	if (oldGoal != newGoal && botAttackersCacheTime == level.time)
	{
		if (oldGoal >= 0 && botR70SiegeObjectiveAssignments[teamSlot][oldGoal] > 0)
		{
			botR70SiegeObjectiveAssignments[teamSlot][oldGoal]--;
		}
		if (newGoal >= 0)
		{
			botR70SiegeObjectiveAssignments[teamSlot][newGoal]++;
		}
	}

	bs->wpDestination = gWPArray[wpIndex];
}

static int Siege_DefendClosestObjective(bot_state_t *bs, int flag)
{
	int bestindex = Siege_FindClosestObjectiveWP(bs, flag);

	if (bestindex == -1)
	{
		return 0;
	}

	BotR70_SetSiegeObjectiveDestination(bs, bestindex);
	bs->destinationGrabTime = level.time + 10000;
	bs->shootGoal = NULL;
	bs->touchGoal = NULL;

	return 1;
}

//Get the closest objective for siege and go after it
int Siege_TargetClosestObjective(bot_state_t *bs, int flag)
{
	int bestindex = -1;
	float testdistance = 0;
	gentity_t *goalent;
	vec3_t a, dif;
	vec3_t mins, maxs;

	mins[0] = -1;
	mins[1] = -1;
	mins[2] = -1;

	maxs[0] = 1;
	maxs[1] = 1;
	maxs[2] = 1;

	if ( bs->wpDestination && (bs->wpDestination->flags & flag) &&
		 bs->wpDestination->associated_entity >= 0 && bs->wpDestination->associated_entity < MAX_GENTITIES &&
		 Siege_ObjectiveIsUsableForBot(&g_entities[bs->wpDestination->associated_entity]) )
	{
		goto hasPoint;
	}

	bestindex = Siege_FindClosestObjectiveWP(bs, flag);

	if (bestindex != -1)
	{
		BotR70_SetSiegeObjectiveDestination(bs, bestindex);
	}
	else
	{
		return 0;
	}
hasPoint:
	goalent = &g_entities[bs->wpDestination->associated_entity];

	if (!goalent)
	{
		return 0;
	}

	VectorSubtract(bs->origin, bs->wpDestination->origin, a);

	testdistance = VectorLength(a);

	dif[0] = (goalent->r.absmax[0]+goalent->r.absmin[0])/2;
	dif[1] = (goalent->r.absmax[1]+goalent->r.absmin[1])/2;
	dif[2] = (goalent->r.absmax[2]+goalent->r.absmin[2])/2;
	//brush models can have tricky origins, so this is our hacky method of getting the center point

	if (goalent->takedamage && testdistance < BOT_MIN_SIEGE_GOAL_SHOOT &&
		EntityVisibleBox(bs->origin, mins, maxs, dif, bs->client, goalent->s.number))
	{
		bs->shootGoal = goalent;
		bs->touchGoal = NULL;
	}
	else if (goalent->use && testdistance < BOT_MIN_SIEGE_GOAL_TRAVEL)
	{
		bs->shootGoal = NULL;
		bs->touchGoal = goalent;
	}
	else
	{ //don't know how to handle this goal object!
		bs->shootGoal = NULL;
		bs->touchGoal = NULL;
	}

	if (BotGetWeaponRange(bs) == BWEAPONRANGE_MELEE ||
		BotGetWeaponRange(bs) == BWEAPONRANGE_SABER)
	{
		bs->shootGoal = NULL; //too risky
	}

	if (bs->touchGoal)
	{
		//G_Printf("Please, master, let me touch it!\n");
		VectorCopy(dif, bs->goalPosition);
	}

	return 1;
}

int Siege_DefendFromAttackers(bot_state_t *bs)
{ //this may be a little cheap, but the best way to find our defending point is probably
  //to just find the nearest person on the opposing team since they'll most likely
  //be on offense in this situation
	int wpClose = -1;
	int i = 0;
	float testdist = 999999;
	int bestindex = -1;
	float bestdist = 999999;
	gentity_t *ent;
	vec3_t a;

	/*
	 * OBP R70: if normal perception already has a nearby attacker, defend
	 * against that known local threat instead of immediately rescanning all 64
	 * clients.  Fall back to the classic scan only when there is no useful
	 * current combat contact.
	 */
	if (bs->currentEnemy && bs->currentEnemy->client &&
		bs->currentEnemy->health > 0 &&
		bs->currentEnemy->client->sess.sessionTeam != TEAM_SPECTATOR &&
		bs->currentEnemy->client->sess.sessionTeam != g_entities[bs->client].client->sess.sessionTeam &&
		(DistanceSquared(bs->currentEnemy->client->ps.origin, bs->origin) <= (1400.0f * 1400.0f) ||
		 BotR70_IsTeamUrgentThreat(bs, bs->currentEnemy)))
	{
		bestindex = bs->currentEnemy->s.number;
	}

	while (bestindex == -1 && i < MAX_CLIENTS)
	{
		ent = &g_entities[i];

		if (ent && ent->client && ent->client->sess.sessionTeam != g_entities[bs->client].client->sess.sessionTeam &&
			ent->health > 0 && ent->client->sess.sessionTeam != TEAM_SPECTATOR)
		{
			VectorSubtract(ent->client->ps.origin, bs->origin, a);

			testdist = VectorLength(a);

			if (testdist < bestdist)
			{
				bestindex = i;
				bestdist = testdist;
			}
		}

		i++;
	}

	if (bestindex == -1)
	{
		return 0;
	}

	wpClose = GetNearestVisibleWP(g_entities[bestindex].client->ps.origin, -1);	

	if (wpClose != -1 && gWPArray[wpClose] && gWPArray[wpClose]->inuse)
	{
		bs->wpDestination = gWPArray[wpClose];
		bs->destinationGrabTime = level.time + 10000;
		return 1;
	}

	return 0;
}

//how many defenders on our team?
int Siege_CountDefenders(bot_state_t *bs)
{
	int slot;

	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS || !g_entities[bs->client].client)
	{
		return 0;
	}

	slot = BotR70_TeamSlot(g_entities[bs->client].client->sess.sessionTeam);
	if (slot < 0)
	{
		return 0;
	}

	Bot_RebuildAttackersCache();
	return botR70SiegeRoleCount[slot][SIEGESTATE_DEFENDER];
}

//how many other players on our team?
int Siege_CountTeammates(bot_state_t *bs)
{
	int slot;

	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS || !g_entities[bs->client].client)
	{
		return 0;
	}

	slot = BotR70_TeamSlot(g_entities[bs->client].client->sess.sessionTeam);
	if (slot < 0)
	{
		return 0;
	}

	Bot_RebuildAttackersCache();
	return botR70TeamClientCount[slot];
}

//see if siege objective completion should take priority in our
//nav routines.
int SiegeTakesPriority(bot_state_t *bs)
{
	int attacker;
	int flagForDefendableObjective;
	int flagForAttackableObjective;
	int defenders, teammates;
	int idleWP;
	wpobject_t *dest_sw = NULL;
	int dosw = 0;
	gclient_t *bcl;
	vec3_t dif;
	trace_t tr;

	if (g_gametype.integer != GT_SIEGE)
	{
		return 0;
	}

	if (!g_siegeBotObjectiveAI.integer)
	{
		return 0;
	}

	bcl = g_entities[bs->client].client;

	if (!bcl)
	{
		return 0;
	}

	if (bs->cur_ps.weapon == WP_BRYAR_PISTOL &&
		(level.time - bs->lastDeadTime) < BOT_MAX_WEAPON_GATHER_TIME)
	{ //get the nearest weapon laying around base before heading off for battle
		idleWP = GetBestIdleGoal(bs);

		if (idleWP != -1 && gWPArray[idleWP] && gWPArray[idleWP]->inuse)
		{
			if (bs->wpDestSwitchTime < level.time)
			{
				bs->wpDestination = gWPArray[idleWP];
			}
			return 1;
		}
	}
	else if (bs->cur_ps.weapon == WP_BRYAR_PISTOL &&
		(level.time - bs->lastDeadTime) < BOT_MAX_WEAPON_CHASE_TIME &&
		bs->wpDestination && bs->wpDestination->weight)
	{
		dest_sw = bs->wpDestination;
		dosw = 1;
	}

	if (bcl->sess.sessionTeam == SIEGETEAM_TEAM1)
	{
		attacker = imperial_attackers;
		flagForDefendableObjective = WPFLAG_SIEGE_REBELOBJ;
		flagForAttackableObjective = WPFLAG_SIEGE_IMPERIALOBJ;
	}
	else
	{
		attacker = rebel_attackers;
		flagForDefendableObjective = WPFLAG_SIEGE_IMPERIALOBJ;
		flagForAttackableObjective = WPFLAG_SIEGE_REBELOBJ;
	}

	if (attacker)
	{
		bs->siegeState = SIEGESTATE_ATTACKER;
	}
	else
	{
		bs->siegeState = SIEGESTATE_DEFENDER;
		defenders = Siege_CountDefenders(bs);
		teammates = Siege_CountTeammates(bs);

		if (defenders > teammates/3 && teammates > 1)
		{ //devote around 1/4 of our team to completing our own side goals even if we're a defender.
		  //If we have no side goals we will realize that later on and join the defenders
			bs->siegeState = SIEGESTATE_ATTACKER;
		}
	}

	if (bs->state_Forced)
	{
		bs->siegeState = bs->state_Forced;
	}

	if (bs->siegeState == SIEGESTATE_ATTACKER)
	{
		if (!Siege_TargetClosestObjective(bs, flagForAttackableObjective))
		{ //looks like we have no goals other than to keep the other team from completing objectives
			Siege_DefendFromAttackers(bs);
			if (bs->shootGoal)
			{
				dif[0] = (bs->shootGoal->r.absmax[0]+bs->shootGoal->r.absmin[0])/2;
				dif[1] = (bs->shootGoal->r.absmax[1]+bs->shootGoal->r.absmin[1])/2;
				dif[2] = (bs->shootGoal->r.absmax[2]+bs->shootGoal->r.absmin[2])/2;
				
				if (!BotPVSCheck(bs->origin, dif))
				{
					bs->shootGoal = NULL;
				}
				else
				{
					trap_Trace(&tr, bs->origin, NULL, NULL, dif, bs->client, MASK_SOLID);

					if (tr.fraction != 1 && tr.entityNum != bs->shootGoal->s.number)
					{
						bs->shootGoal = NULL;
					}
				}
			}
		}
	}
	else if (bs->siegeState == SIEGESTATE_DEFENDER)
	{
		if (!Siege_DefendFromAttackers(bs))
		{
			Siege_DefendClosestObjective(bs, flagForDefendableObjective);
		}
		if (bs->shootGoal)
		{
			dif[0] = (bs->shootGoal->r.absmax[0]+bs->shootGoal->r.absmin[0])/2;
			dif[1] = (bs->shootGoal->r.absmax[1]+bs->shootGoal->r.absmin[1])/2;
			dif[2] = (bs->shootGoal->r.absmax[2]+bs->shootGoal->r.absmin[2])/2;
				
			if (!BotPVSCheck(bs->origin, dif))
			{
				bs->shootGoal = NULL;
			}
			else
			{
				trap_Trace(&tr, bs->origin, NULL, NULL, dif, bs->client, MASK_SOLID);

				if (tr.fraction != 1 && tr.entityNum != bs->shootGoal->s.number)
				{
					bs->shootGoal = NULL;
				}
			}
		}
	}
	else
	{ //get busy!
		Siege_TargetClosestObjective(bs, flagForAttackableObjective);
		if (bs->shootGoal)
		{
			dif[0] = (bs->shootGoal->r.absmax[0]+bs->shootGoal->r.absmin[0])/2;
			dif[1] = (bs->shootGoal->r.absmax[1]+bs->shootGoal->r.absmin[1])/2;
			dif[2] = (bs->shootGoal->r.absmax[2]+bs->shootGoal->r.absmin[2])/2;
				
			if (!BotPVSCheck(bs->origin, dif))
			{
				bs->shootGoal = NULL;
			}
			else
			{
				trap_Trace(&tr, bs->origin, NULL, NULL, dif, bs->client, MASK_SOLID);

				if (tr.fraction != 1 && tr.entityNum != bs->shootGoal->s.number)
				{
					bs->shootGoal = NULL;
				}
			}
		}
	}

	if (dosw)
	{ //allow siege objective code to run, but if after a particular item then keep going after it
		bs->wpDestination = dest_sw;
	}

	return 1;
}

// Replace only a route that this objective code owns. Combat, player orders,
// and route recovery may legitimately have selected another destination.
static void BotClearObjectiveRoute(bot_state_t *bs)
{
	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS)
	{
		return;
	}
	if (bs->wpDestination == botObjectiveWaypoint[bs->client])
	{
		bs->wpDestination = NULL;
		bs->destinationGrabTime = 0;
	}
	botObjectiveEntityPlusOne[bs->client] = 0;
	botObjectiveWaypoint[bs->client] = NULL;
}

static int BotRouteToObjective(bot_state_t *bs, gentity_t *goal, int refreshMsec)
{
	int wpClose;
	int clientNum;

	if (!bs || !bs->wpCurrent || bs->client < 0 || bs->client >= MAX_CLIENTS ||
		!goal || !goal->inuse)
	{
		return 0;
	}
	clientNum = bs->client;
	if (botObjectiveEntityPlusOne[clientNum] != goal->s.number + 1 ||
		!bs->wpDestination || bs->wpDestination != botObjectiveWaypoint[clientNum] ||
		bs->destinationGrabTime <= level.time)
	{
		wpClose = GetNearestVisibleWP(goal->client ? goal->client->ps.origin : goal->r.currentOrigin,
			goal->s.number);
		if (wpClose < 0 || wpClose >= gWPNum || !gWPArray[wpClose] || !gWPArray[wpClose]->inuse)
		{
			BotClearObjectiveRoute(bs);
			return 0;
		}
		bs->wpDestination = gWPArray[wpClose];
		bs->destinationGrabTime = level.time + refreshMsec;
		botObjectiveEntityPlusOne[clientNum] = goal->s.number + 1;
		botObjectiveWaypoint[clientNum] = bs->wpDestination;
	}
	return 1;
}

// Hunt the current live master, or the unowned saber. The shared client
// snapshot supplies the owner; 128 bots do not each rescan every client.
int JMTakesPriority(bot_state_t *bs)
{
	gentity_t *goal;

	if (g_gametype.integer != GT_JEDIMASTER || !bs)
	{
		return 0;
	}
	if (bs->cur_ps.isJediMaster)
	{
		BotClearObjectiveRoute(bs);
		return 0;
	}
	goal = BotJediMasterEntity();
	bs->jmState = goal ? goal->s.number : -1;
	if (!goal)
	{
		goal = gJMSaberEnt;
	}
	if (!goal || !goal->inuse)
	{
		BotClearObjectiveRoute(bs);
		return 0;
	}
	return BotRouteToObjective(bs, goal, g_jediMasterBotAI.integer ? 2500 : 4000);
}


//see if holocron priorities should take priority in our nav routines.
static int BotHolocronHeldCount(const playerState_t *ps)
{
	int i;
	int count = 0;

	if (!ps)
	{
		return 0;
	}

	for (i = 0; i < NUM_FORCE_POWERS; i++)
	{
		if (ps->holocronsCarried[i])
		{
			count++;
		}
	}

	return count;
}

static int BotHolocronBaseValue(int forcePower)
{
	switch (forcePower)
	{
		case FP_SPEED:
		case FP_PUSH:
		case FP_PULL:
		case FP_SABER_OFFENSE:
		case FP_SABER_DEFENSE:
		case FP_SABERTHROW:
			return 90;
		case FP_LIGHTNING:
		case FP_GRIP:
		case FP_DRAIN:
		case FP_RAGE:
			return 85;
		case FP_ABSORB:
		case FP_SEE:
		case FP_PROTECT:
			return 75;
		case FP_LEVITATION:
			return 65;
		case FP_HEAL:
		case FP_TEAM_HEAL:
		case FP_TEAM_FORCE:
		case FP_TELEPATHY:
			return 55;
		default:
			return 45;
	}
}

static int BotHolocronStyleValue(bot_state_t *bs, int forcePower)
{
	int value = BotHolocronBaseValue(forcePower);

	if (!bs)
	{
		return value;
	}

	// TAB bots pressure aggressively, so offensive and mobility powers are worth more.
	if (bs->settings.botType == BOT_TAB)
	{
		switch (forcePower)
		{
			case FP_SPEED:
			case FP_PUSH:
			case FP_PULL:
			case FP_LIGHTNING:
			case FP_GRIP:
			case FP_DRAIN:
			case FP_RAGE:
				value += 20;
				break;
			default:
				break;
		}
	}
	else if (bs->settings.botType == BOT_AOTC)
	{
		// AOTC-style bots are more positional/defensive; value survival powers more.
		switch (forcePower)
		{
			case FP_ABSORB:
			case FP_PROTECT:
			case FP_SEE:
			case FP_LEVITATION:
			case FP_SABER_DEFENSE:
				value += 20;
				break;
			default:
				break;
		}
	}
	else if (bs->settings.botType == BOT_HYBRID)
	{
		switch (forcePower)
		{
			case FP_SPEED:
			case FP_PUSH:
			case FP_PULL:
			case FP_ABSORB:
			case FP_SABER_OFFENSE:
			case FP_SABER_DEFENSE:
				value += 10;
				break;
			default:
				break;
		}
	}

	// Saber-biased bots should care about saber/mobility holocrons more than generic powers.
	if (bs->cur_ps.weapon == WP_SABER)
	{
		switch (forcePower)
		{
			case FP_SPEED:
			case FP_PUSH:
			case FP_PULL:
			case FP_SABER_OFFENSE:
			case FP_SABER_DEFENSE:
			case FP_SABERTHROW:
				value += 15;
				break;
			default:
				break;
		}
	}

	return value;
}

static void BotRefreshHolocronEntities(void)
{
	int i;
	// Held holocrons stay in this list; their live pickup state is checked per
	// query. Only discovering newly spawned entities needs a world-list walk.
	if (botHolocronCacheTime >= 0 && level.time >= botHolocronCacheTime &&
		level.time - botHolocronCacheTime < 1000)
	{
		return;
	}
	botHolocronCount = 0;
	for (i = level.maxclients; i < level.num_entities && i < MAX_GENTITIES; i++)
	{
		if (g_entities[i].inuse && g_entities[i].s.eType == ET_HOLOCRON)
		{
			botHolocronEntities[botHolocronCount++] = i;
		}
	}
	botHolocronCacheTime = level.time;
}

static qboolean BotHolocronAvailable(const bot_state_t *bs, const gentity_t *ent)
{
	return bs && ent && ent->inuse && ent->s.eType == ET_HOLOCRON &&
		ent->count >= 0 && ent->count < NUM_FORCE_POWERS && ent->s.modelindex && !ent->enemy &&
		!bs->cur_ps.holocronsCarried[ent->count] &&
		!(bs->cur_ps.holocronCantTouch == ent->s.number && bs->cur_ps.holocronCantTouchTime > level.time);
}

int HolocronTakesPriority(bot_state_t *bs)
{
	int i;
	gentity_t *bestEnt = NULL;
	float bestDist2 = 999999999.9f;
	float bestScore = -999999999.9f;
	vec3_t dif;
	int grabDelay;
	int heldCount;

	if (g_gametype.integer != GT_HOLOCRON)
	{
		return 0;
	}

	if (!bs || !bs->wpCurrent)
	{
		return 0;
	}

	heldCount = BotHolocronHeldCount(&bs->cur_ps);

	BotRefreshHolocronEntities();
	// Actual game pickups are ET_HOLOCRON, not item_holocron item definitions.
	// Keep the established scoring (or closest-first compatibility option).
	for (i = 0; i < botHolocronCount; i++)
	{
		gentity_t *ent = &g_entities[botHolocronEntities[i]];
		int forcePower;
		float d2;
		float score;

		if (!BotHolocronAvailable(bs, ent))
		{
			continue;
		}
		forcePower = ent->count;

		VectorSubtract(ent->r.currentOrigin, bs->origin, dif);
		d2 = dif[0]*dif[0] + dif[1]*dif[1] + dif[2]*dif[2];

		if (!g_holocronBotPriority.integer)
		{
			if (d2 < bestDist2)
			{
				bestDist2 = d2;
				bestEnt = ent;
			}
			continue;
		}

		score = (float)BotHolocronStyleValue(bs, forcePower);

		// Nearby useful holocrons should win over distant, low-value pickups.
		if (d2 < 256.0f * 256.0f)
		{
			score += 45.0f;
		}
		else if (d2 < 512.0f * 512.0f)
		{
			score += 25.0f;
		}
		else if (d2 > 1600.0f * 1600.0f)
		{
			score -= 35.0f;
		}

		// Do not run across the map for another pickup while under immediate pressure.
		if (bs->currentEnemy && bs->frame_Enemy_Len < 768.0f && d2 > 700.0f * 700.0f)
		{
			score -= 60.0f;
		}

		// Bots that are already well loaded should only chase extra powers when nearby or very valuable.
		if (heldCount >= 4 && d2 > 512.0f * 512.0f)
		{
			score -= 50.0f;
		}
		else if (heldCount >= 2 && d2 > 1200.0f * 1200.0f)
		{
			score -= 25.0f;
		}

		// Keep some distance sensitivity in the score without making it purely closest-first.
		score -= (d2 / (1024.0f * 1024.0f)) * 20.0f;

		if (score > bestScore || (score == bestScore && d2 < bestDist2))
		{
			bestScore = score;
			bestDist2 = d2;
			bestEnt = ent;
		}
	}

	if (!bestEnt)
	{
		BotClearObjectiveRoute(bs);
		return 0;
	}

	// If priority is enabled but every candidate is poor, keep current combat/navigation behavior.
	if (g_holocronBotPriority.integer && bestScore < 20.0f)
	{
		BotClearObjectiveRoute(bs);
		return 0;
	}

	// Update destination occasionally (keeps them committed but responsive).
	// Style: TAB pressures harder; AOTC commits slightly longer; HYBRID in-between.
	grabDelay = 4000;
	if (bs->settings.botType == BOT_TAB)
	{
		grabDelay = 2500;
	}
	else if (bs->settings.botType == BOT_AOTC)
	{
		grabDelay = 5000;
	}
	else if (bs->settings.botType == BOT_HYBRID)
	{
		grabDelay = 3500;
	}

	return BotRouteToObjective(bs, bestEnt, grabDelay);
}

//see if we already have an item/powerup/etc. that is associated
//with this waypoint.
int BotHasAssociated(bot_state_t *bs, wpobject_t *wp)
{
	gentity_t *as;

	if (wp->associated_entity == ENTITYNUM_NONE)
	{ //make it think this is an item we have so we don't go after nothing
		return 1;
	}

	as = &g_entities[wp->associated_entity];

	if (!as || !as->item)
	{
		return 0;
	}

	if (as->item->giType == IT_WEAPON)
	{
		if (bs->cur_ps.stats[STAT_WEAPONS] & (1 << as->item->giTag))
		{
			return 1;
		}

		return 0;
	}
	else if (as->item->giType == IT_HOLDABLE)
	{
		if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << as->item->giTag))
		{
			return 1;
		}

		return 0;
	}
	else if (as->item->giType == IT_POWERUP)
	{
		if (bs->cur_ps.powerups[as->item->giTag])
		{
			return 1;
		}

		return 0;
	}
	else if (as->item->giType == IT_AMMO)
	{
		if (bs->cur_ps.ammo[as->item->giTag] > 10) //hack
		{
			return 1;
		}

		return 0;
	}

	return 0;
}

//[NewGameTypes][EnhancedImpliment]
/*
extern int num_flags; // Current total number of scenario flags...
int wplist[256];

//get the index to the nearest visible waypoint in the global trail
int GetNearestVisibleWPList(vec3_t org, int ignore)
{
	int i;
	float bestdist;
	float flLen;
	int bestindex;
	vec3_t a, mins, maxs;
	int wplist_number = 0;

	i = 0;
	if (g_RMG.integer)
	{
		bestdist = 300;
	}
	else
	{
		bestdist = 300;//99999;
				   //don't trace over 800 units away to avoid GIANT HORRIBLE SPEED HITS ^_^
	}
	bestindex = -1;

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = -1;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 1;

	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse && VectorDistance(org, gWPArray[i]->origin) < 300)
		{
			VectorSubtract(org, gWPArray[i]->origin, a);
			flLen = VectorLength(a);

			if (OrgVisibleBox(org, mins, maxs, gWPArray[i]->origin, ignore))
			{
				wplist[wplist_number] = i;
				wplist_number++;
				
				if (wplist_number >= 256)
					break;
			}
		}

		//i++;
		i+=Q_irand(0,4); // Search randmly for speed...
	}

	return wplist_number;
}

qboolean FlagWPsInitialized = qfalse;

int Scenario_GetBestIdleGoal(bot_state_t *bs)
{
//	int i = 0;
	int highestweight = 0;
	int desiredindex = -1;
	int dist_to_weight = 0;
	int traildist;
	int test_flag = 0;
	int flagindex = -1;

	if (!bs->wpCurrent)
	{
		return -1;
	}

	if (bs->wpDestination && bs->wpDestination->index 
		&& VectorDistance(bs->cur_ps.origin, gWPArray[bs->wpDestination->index]->origin) > 64)
		return bs->wpDestination->index; // Already have a place to go.. Don't think more...

	if (!FlagWPsInitialized)
	{
		for (test_flag = 0; test_flag < num_flags; test_flag++)
		{// Let's record waypoints close to the flag for faster access later...
			if (flag_list[test_flag].flagentity)
			{
				int num_points = GetNearestVisibleWPList(flag_list[test_flag].flagentity->s.origin, flag_list[test_flag].flagentity->s.number);
				int test = 0;

				while (test < num_points)
				{
					flag_list[test_flag].closeWaypoints[test] = wplist[test];
					test++;
				}
				flag_list[test_flag].num_waypoints = num_points;

				//G_Printf("Flag %i has %i close waypoints.\n", test_flag, num_points);
			}
		}

		FlagWPsInitialized = qtrue;
	}

	for (test_flag = 0; test_flag < num_flags; test_flag++)
	{// Find the best route to follow to a flag not owned by us...
		if (flag_list[test_flag].flagentity)
		{
			if (g_entities[bs->cur_ps.clientNum].client->sess.sessionTeam != flag_list[test_flag].flagentity->s.teamowner)
			{// Let's find the best enemy/neutral flag to head to...
				int test = 0;

				while (test < flag_list[test_flag].num_waypoints)
				{
					traildist = TotalTrailDistance(bs->wpCurrent->index, flag_list[test_flag].closeWaypoints[test], bs);

					if (traildist != -1 && traildist < dist_to_weight)
					{
						dist_to_weight = (int)traildist/10000;
						dist_to_weight = (gWPArray[wplist[test]]->weight)-dist_to_weight;

						highestweight = dist_to_weight;
						desiredindex = flag_list[test_flag].closeWaypoints[test];
						flagindex = test_flag;
						//break;
					}
					test++;
				}

				//if (desiredindex >= 0)
				//	break;
			}
		}
	}

	//set our traversal direction based on the index of the point
	bs->wpDirection = 1;

	return desiredindex;
}
*/
//[/NewGameTypes][EnhancedImpliment]


//we don't really have anything we want to do right now,
//let's just find the best thing to do given the current
//situation.
int GetBestIdleGoal(bot_state_t *bs)
{
	int i = 0;
	int highestweight = 0;
	int desiredindex = -1;
	int dist_to_weight = 0;
	int traildist;

	//[NewGameTypes][EnhancedImpliment]
	/*
	if (g_gametype.integer == GT_SCENARIO)
		return Scenario_GetBestIdleGoal(bs);
	*/
	//[/NewGameTypes][EnhancedImpliment]

	if (!bs->wpCurrent)
	{
		return -1;
	}

	if (bs->isCamper != 2)
	{
		if (bs->randomNavTime < level.time)
		{
			if (Q_irand(1, 10) < 5)
			{
				bs->randomNav = 1;
			}
			else
			{
				bs->randomNav = 0;
			}
			
			bs->randomNavTime = level.time + Q_irand(5000, 15000);
		}
	}

	if (bs->randomNav)
	{ //stop looking for items and/or camping on them
		return -1;
	}

	//[BotTweaks] UNIQUEFIX - why are we doing this?
	/*
	if (bs->wpDestination && bs->wpDestination->index 
		&& VectorDistance(bs->cur_ps.origin, gWPArray[bs->wpDestination->index]->origin) > 64)
		return bs->wpDestination->index; // Already have a place to go.. Don't think more...
	*/
	//[/BotTweaks]	

	while (i < gWPNum)
	{
		if (gWPArray[i] &&
			gWPArray[i]->inuse &&
			(gWPArray[i]->flags & WPFLAG_GOALPOINT) &&
			gWPArray[i]->weight > highestweight &&
			!BotHasAssociated(bs, gWPArray[i]))
		{
			//[Linux] type cast fixes for g++		
			traildist = (int) TotalTrailDistance(bs->wpCurrent->index, i, bs);
			//traildist = TotalTrailDistance(bs->wpCurrent->index, i, bs);
			//[/Linux]

			if (traildist != -1)
			{
				dist_to_weight = (int)traildist/10000;
				//[Linux] type cast fixes for g++
				dist_to_weight = (int) ((gWPArray[i]->weight)-dist_to_weight);
				//dist_to_weight = (gWPArray[i]->weight)-dist_to_weight;
				//[/Linux]

				if (dist_to_weight > highestweight)
				{
					highestweight = dist_to_weight;
					desiredindex = i;
				}
			}
		}

		i++;
	}

	return desiredindex;
}

//go through the list of possible priorities for navigating
//and work out the best destination point.
void GetIdealDestination(bot_state_t *bs)
{
	int tempInt, cWPIndex, bChicken, idleWP;
	float distChange, plusLen, minusLen;
	vec3_t usethisvec, a;
	gentity_t *badthing;

#ifdef _DEBUG
	trap_Cvar_Update(&bot_nogoals);

	if (bot_nogoals.integer)
	{
		return;
	}
#endif

	if (!bs->wpCurrent)
	{
		return;
	}

	// OBP R66: react to nearby explosive threats promptly without rescanning the
	// entire entity list every think.  escapeDirTime still controls route reversal
	// below; it no longer creates a multi-second sensory blind spot.
	badthing = BotR66_GetCachedDanger(bs, qtrue);

	if (badthing && badthing->inuse &&
		badthing->health > 0 && badthing->takedamage)
	{
		bs->dangerousObject = badthing;
	}
	else
	{
		bs->dangerousObject = NULL;
	}

	if (!badthing && bs->wpDestIgnoreTime > level.time)
	{
		return;
	}

	if (!badthing && bs->dontGoBack > level.time)
	{
		if (bs->wpDestination)
		{
			bs->wpStoreDest = bs->wpDestination;
		}
		bs->wpDestination = NULL;
		return;
	}
	else if (!badthing && bs->wpStoreDest)
	{ //after we finish running away, switch back to our original destination
		bs->wpDestination = bs->wpStoreDest;
		bs->wpStoreDest = NULL;
	}

	if (badthing && bs->wpCamping)
	{
		bs->wpCamping = NULL;
	}

	// Voluntary camping must not swallow an active game objective. Explicit
	// defensive CTF orders retain their camp; ordinary movement recovery above
	// and nearby explosive avoidance still take precedence.
	if (bs->wpCamping &&
		!((g_gametype.integer == GT_CTF || g_gametype.integer == GT_CTY) &&
		  (CarryingCapObjective(bs) || (bs->ctfState && bs->ctfState != CTFSTATE_DEFENDER))) &&
		g_gametype.integer != GT_HOLOCRON &&
		!(g_gametype.integer == GT_JEDIMASTER && !bs->cur_ps.isJediMaster))
	{
		bs->wpDestination = bs->wpCamping;
		return;
	}

	if (!badthing && CTFTakesPriority(bs))
	{
		if (bs->ctfState)
		{
			bs->runningToEscapeThreat = 1;
			if (bs->ctfState != CTFSTATE_DEFENDER)
			{
				bs->wpCamping = NULL;
				bs->isCamping = 0;
			}
		}
		return;
	}
	else if (!badthing && SiegeTakesPriority(bs))
	{
		if (bs->siegeState)
		{
			bs->runningToEscapeThreat = 1;
		}
		return;
	}
	else if (!badthing && HolocronTakesPriority(bs))
	{
		bs->runningToEscapeThreat = 1;
		bs->wpCamping = NULL;
		bs->isCamping = 0;
		return;
	}
	else if (!badthing && JMTakesPriority(bs))
	{
		bs->runningToEscapeThreat = 1;
		bs->wpCamping = NULL;
		bs->isCamping = 0;
		return; // Do not overwrite the master/saber route with a revenge target.
	}
	if (bs->wpCamping)
	{
		bs->wpDestination = bs->wpCamping;
		return;
	}

	if (badthing)
	{
		bs->runningLikeASissy = level.time + 100;

		if (bs->wpDestination)
		{
			bs->wpStoreDest = bs->wpDestination;
		}
		bs->wpDestination = NULL;

		if (bs->wpDirection)
		{
			tempInt = bs->wpCurrent->index+1;
		}
		else
		{
			tempInt = bs->wpCurrent->index-1;
		}

		if (gWPArray[tempInt] && gWPArray[tempInt]->inuse && bs->escapeDirTime < level.time)
		{
			VectorSubtract(badthing->s.pos.trBase, bs->wpCurrent->origin, a);
			plusLen = VectorLength(a);
			VectorSubtract(badthing->s.pos.trBase, gWPArray[tempInt]->origin, a);
			minusLen = VectorLength(a);

			if (plusLen < minusLen)
			{
				if (bs->wpDirection)
				{
					bs->wpDirection = 0;
				}
				else
				{
					bs->wpDirection = 1;
				}

				bs->wpCurrent = gWPArray[tempInt];

				bs->escapeDirTime = level.time + Q_irand(500, 1000);//Q_irand(1000, 1400);

				//G_Printf("Escaping from scary bad thing [%s]\n", badthing->classname);
			}
		}
		//G_Printf("Run away run away run away!\n");
		return;
	}

	distChange = 0; //keep the compiler from complaining

	tempInt = BotGetWeaponRange(bs);

	if (tempInt == BWEAPONRANGE_MELEE)
	{
		distChange = 1;
	}
	else if (tempInt == BWEAPONRANGE_SABER)
	{
		distChange = 1;
	}
	else if (tempInt == BWEAPONRANGE_MID)
	{
		distChange = 128;
	}
	else if (tempInt == BWEAPONRANGE_LONG)
	{
		distChange = 300;
	}

	//RACC - Go after your revenge enemy if you can get to him from there.
	if (bs->revengeEnemy && bs->revengeEnemy->health > 0 &&
		bs->revengeEnemy->client &&
		(bs->revengeEnemy->s.eType == ET_NPC ||
			bs->revengeEnemy->client->pers.connected == CON_CONNECTED) &&
		PassStandardEnemyChecks(bs, bs->revengeEnemy))
	{
		// if we hate someone, always try to get to them
		if (bs->wpDestSwitchTime < level.time)
		{
			if (bs->revengeEnemy->client)
			{
				VectorCopy(bs->revengeEnemy->client->ps.origin, usethisvec);
			}
			else
			{
				VectorCopy(bs->revengeEnemy->s.origin, usethisvec);
			}

			tempInt = GetNearestVisibleWP(usethisvec, 0);

			if (tempInt != -1 && TotalTrailDistance(bs->wpCurrent->index, tempInt, bs) != -1)
			{
				bs->wpDestination = gWPArray[tempInt];
				bs->wpDestSwitchTime = level.time + Q_irand(5000, 10000);
			}
		}
	}
	else if (bs->squadLeader && bs->squadLeader->health > 0 &&
		bs->squadLeader->client &&
		(bs->squadLeader->s.eType == ET_NPC ||
			bs->squadLeader->client->pers.connected == CON_CONNECTED))
	{
		if (bs->wpDestSwitchTime < level.time)
		{
			if (bs->squadLeader->client)
			{
				VectorCopy(bs->squadLeader->client->ps.origin, usethisvec);

				// OBP R71: once regrouped, follow an offset formation point rather
				// than routing every squad bot to the leader's exact feet.  Use the
				// leader's travel direction when moving, facing direction otherwise.
				if (DistanceSquared(bs->origin, usethisvec) < (900.0f * 900.0f))
				{
					vec3_t leaderFwd, leaderRight, leaderAngles;
					VectorCopy(bs->squadLeader->client->ps.velocity, leaderFwd);
					leaderFwd[2] = 0.0f;
					if (VectorNormalize(leaderFwd) < 0.2f)
					{
						VectorCopy(bs->squadLeader->client->ps.viewangles, leaderAngles);
						leaderAngles[PITCH] = 0.0f;
						leaderAngles[ROLL] = 0.0f;
						AngleVectors(leaderAngles, leaderFwd, leaderRight, NULL);
					}
					else
					{
						VectorSet(leaderRight, -leaderFwd[1], leaderFwd[0], 0.0f);
					}

					VectorMA(usethisvec, -BOT_R71_FORMATION_BACK, leaderFwd, usethisvec);
					VectorMA(usethisvec, (bs->client & 1) ? BOT_R71_FORMATION_SIDE : -BOT_R71_FORMATION_SIDE,
						leaderRight, usethisvec);
				}
			}
			else
			{
				VectorCopy(bs->squadLeader->s.origin, usethisvec);
			}

			tempInt = GetNearestVisibleWP(usethisvec, 0);

			if (tempInt != -1 && TotalTrailDistance(bs->wpCurrent->index, tempInt, bs) != -1)
			{
				bs->wpDestination = gWPArray[tempInt];
				bs->wpDestSwitchTime = level.time + Q_irand(5000, 10000);
			}
		}
	}

	else if (bs->currentEnemy)
	{
		if (bs->currentEnemy->client)
		{
			VectorCopy(bs->currentEnemy->client->ps.origin, usethisvec);
		}
		else
		{
			VectorCopy(bs->currentEnemy->s.origin, usethisvec);
		}

		bChicken = BotIsAChickenWuss(bs);
		bs->runningToEscapeThreat = bChicken;

		if (bs->frame_Enemy_Len < distChange || (bChicken && bChicken != 2))
		{
			cWPIndex = bs->wpCurrent->index;

			if (bs->frame_Enemy_Len > 400)
			{ //good distance away, start running toward a good place for an item or powerup or whatever
				idleWP = GetBestIdleGoal(bs);

				if (idleWP != -1 && gWPArray[idleWP] && gWPArray[idleWP]->inuse)
				{
					bs->wpDestination = gWPArray[idleWP];
				}
			}
			else if (gWPArray[cWPIndex-1] && gWPArray[cWPIndex-1]->inuse &&
				gWPArray[cWPIndex+1] && gWPArray[cWPIndex+1]->inuse)
			{
				VectorSubtract(gWPArray[cWPIndex+1]->origin, usethisvec, a);
				plusLen = VectorLength(a);
				VectorSubtract(gWPArray[cWPIndex-1]->origin, usethisvec, a);
				minusLen = VectorLength(a);

				if (minusLen > plusLen)
				{
					bs->wpDestination = gWPArray[cWPIndex-1];
				}
				else
				{
					bs->wpDestination = gWPArray[cWPIndex+1];
				}
			}
		}
		else if (bChicken != 2 && bs->wpDestSwitchTime < level.time)
		{
			tempInt = GetNearestVisibleWP(usethisvec, 0);

			if (tempInt != -1 && TotalTrailDistance(bs->wpCurrent->index, tempInt, bs) != -1)
			{
				bs->wpDestination = gWPArray[tempInt];

				if (g_gametype.integer == GT_COOPERATIVE)
				{ //be more aggressive
					bs->wpDestSwitchTime = level.time + Q_irand(300, 1000);
				}
				else
				{
					bs->wpDestSwitchTime = level.time + Q_irand(1000, 5000);
				}
			}
		}
	}

	if (!bs->wpDestination && bs->wpDestSwitchTime < level.time)
	{
		//G_Printf("I need something to do\n");
		idleWP = GetBestIdleGoal(bs);

		if (idleWP != -1 && gWPArray[idleWP] && gWPArray[idleWP]->inuse)
		{
			bs->wpDestination = gWPArray[idleWP];
		}
	}
}

//Assign simple CTF roles to all bots on a team.  This is intentionally
//conservative: humans are never changed, player-forced bot orders are respected,
//and the old squad commander logic remains as a fallback when disabled.
static qboolean BotCTFTeamRoleAssignment(bot_state_t *bs)
{
	int myTeam;
	int myFlag;
	int enemyFlag;
	int teamSlot;
	int roleSignature;
	int i;
	int teamBots[MAX_CLIENTS];
	int numTeamBots = 0;
	int defendersWanted;
	int defendersAssigned = 0;
	int attackersAssigned = 0;
	int escortsAssigned = 0;
	int returnersAssigned = 0;
	int returnersWanted = 1;
	qboolean enemyHasOurFlag = qfalse;
	qboolean ownFlagDropped = qfalse;
	qboolean weHaveEnemyFlag = qfalse;
	gentity_t *carrierEnt = NULL;
	gentity_t *ent;
	gentity_t *enemyCarrier = NULL;
	gentity_t *ownDroppedFlag = NULL;
	bot_state_t *bst;

	qboolean isCTY = (g_gametype.integer == GT_CTY);

	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS)
	{
		return qfalse;
	}

	// CTF and CTY share the same low-level flag navigation states, but CTY gets
	// its own cvar so Ysalamiri-specific tuning can evolve independently.
	if (g_gametype.integer != GT_CTF && g_gametype.integer != GT_CTY)
	{
		return qfalse;
	}

	if ((!isCTY && !g_ctfBotRoles.integer) || (isCTY && !g_ctyBotRoles.integer))
	{
		return qfalse;
	}

	ent = &g_entities[bs->client];
	if (!ent->client)
	{
		return qfalse;
	}

	myTeam = ent->client->sess.sessionTeam;
	if (myTeam != TEAM_RED && myTeam != TEAM_BLUE)
	{
		return qfalse;
	}

	if (!flagRed || !flagBlue || !eFlagRed || !eFlagBlue)
	{
		return qfalse;
	}

	if (myTeam == TEAM_RED)
	{
		myFlag = PW_REDFLAG;
		enemyFlag = PW_BLUEFLAG;
		ownDroppedFlag = droppedRedFlag;
	}
	else
	{
		myFlag = PW_BLUEFLAG;
		enemyFlag = PW_REDFLAG;
		ownDroppedFlag = droppedBlueFlag;
	}

	if (ownDroppedFlag && (ownDroppedFlag->flags & FL_DROPPED_ITEM) &&
		ownDroppedFlag->classname && strcmp(ownDroppedFlag->classname, "freed") != 0)
	{
		ownFlagDropped = qtrue;
	}

	/*
	 * OBP R70: preserve the calm role cadence, but invalidate it immediately
	 * when the flag situation or bot-team size changes.  R69 could take up to
	 * ten seconds to notice a steal/drop/capture if it happened just after an
	 * assignment pass.
	 */
	Bot_RebuildAttackersCache();
	teamSlot = BotR70_TeamSlot(myTeam);
	roleSignature = (botR70TeamBotCount[teamSlot] << 4);
	if (botR70FlagCarrierPlusOne[teamSlot])
	{
		roleSignature |= 1;
	}
	if (botR70FlagCarrierPlusOne[1 - teamSlot])
	{
		roleSignature |= 2;
	}
	if (ownFlagDropped)
	{
		roleSignature |= 4;
	}
	if (((myTeam == TEAM_RED) ? droppedBlueFlag : droppedRedFlag) &&
		(((myTeam == TEAM_RED) ? droppedBlueFlag : droppedRedFlag)->flags & FL_DROPPED_ITEM))
	{
		roleSignature |= 8;
	}

	if (botCTFRoleUpdateTime[myTeam] > level.time &&
		botR70CTFRoleSignature[myTeam] == roleSignature)
	{
		return qtrue;
	}
	botR70CTFRoleSignature[myTeam] = roleSignature;
	botCTFRoleUpdateTime[myTeam] = level.time + 6000 + Q_irand(0, 2000);

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		gentity_t *check = &g_entities[i];

		if (!check->inuse || !check->client)
		{
			continue;
		}

		if (check->client->sess.sessionTeam == myTeam && check->client->ps.powerups[enemyFlag])
		{
			weHaveEnemyFlag = qtrue;
			carrierEnt = check;
		}
		else if (check->client->sess.sessionTeam != TEAM_SPECTATOR &&
			check->client->sess.sessionTeam != myTeam && check->client->ps.powerups[myFlag])
		{
			enemyHasOurFlag = qtrue;
			enemyCarrier = check;
		}

		if (check->client->sess.sessionTeam == myTeam && botstates[i])
		{
			teamBots[numTeamBots++] = i;
		}
	}

	if (!numTeamBots)
	{
		return qtrue;
	}

	defendersWanted = (numTeamBots >= 3) ? 1 : 0;

	//First pass: forced orders and flag carriers keep their special states.
	for (i = 0; i < numTeamBots; i++)
	{
		bst = botstates[teamBots[i]];
		if (!bst)
		{
			continue;
		}

		if (bst->state_Forced)
		{
			bst->ctfState = bst->state_Forced;
			continue;
		}

		if (g_entities[teamBots[i]].client->ps.powerups[enemyFlag])
		{
			bst->ctfState = CTFSTATE_GETFLAGHOME;
		}
		else
		{
			bst->ctfState = CTFSTATE_NONE;
		}
	}

	//Second pass: if our flag/Ysalamiri is stolen or dropped, assign the
	// closest eligible bot(s) to return it.  Avoid sending the entire team and
	// leave carriers/forced-order bots alone.
	if (((isCTY && g_ctyBotReturnPriority.integer) ||
		(!isCTY && g_ctfBotReturnFlagPriority.integer)) &&
		(enemyHasOurFlag || ownFlagDropped))
	{
		returnersWanted = (ownFlagDropped && numTeamBots >= 5) ? 2 : 1;

		while (returnersAssigned < returnersWanted)
		{
			int bestBot = -1;
			float bestDist = 999999999.0f;
			vec3_t targetOrigin;

			if (ownFlagDropped && ownDroppedFlag)
			{
				VectorCopy(ownDroppedFlag->s.pos.trBase, targetOrigin);
			}
			else if (enemyCarrier && enemyCarrier->client)
			{
				VectorCopy(enemyCarrier->client->ps.origin, targetOrigin);
			}
			else
			{
				break;
			}

			for (i = 0; i < numTeamBots; i++)
			{
				float distSq;

				bst = botstates[teamBots[i]];
				if (!bst || bst->state_Forced || bst->ctfState != CTFSTATE_NONE)
				{
					continue;
				}

				distSq = DistanceSquared(g_entities[teamBots[i]].client->ps.origin, targetOrigin);
				if (distSq < bestDist)
				{
					bestDist = distSq;
					bestBot = teamBots[i];
				}
			}

			if (bestBot == -1)
			{
				break;
			}

			botstates[bestBot]->ctfState = CTFSTATE_RETRIEVAL;
			returnersAssigned++;
		}
	}
	else if (enemyHasOurFlag)
	{
		for (i = 0; i < numTeamBots; i++)
		{
			bst = botstates[teamBots[i]];
			if (!bst || bst->state_Forced || bst->ctfState == CTFSTATE_GETFLAGHOME)
			{
				continue;
			}

			bst->ctfState = CTFSTATE_RETRIEVAL;
			returnersAssigned++;
			break;
		}
	}

	//Third pass: if we have the enemy flag, assign one or two nearby escorts
	//when escort AI is enabled.  Returners are assigned first above so our own
	//flag recovery still wins when the team is under pressure.
	if (((isCTY && g_ctyBotEscortAI.integer) || (!isCTY && g_ctfBotEscortAI.integer)) &&
		weHaveEnemyFlag && carrierEnt && carrierEnt->client)
	{
		int escortsWanted = (numTeamBots >= 5 && !enemyHasOurFlag) ? 2 : 1;

		while (escortsAssigned < escortsWanted)
		{
			int bestBot = -1;
			float bestDist = 999999999.0f;

			for (i = 0; i < numTeamBots; i++)
			{
				float distSq;

				bst = botstates[teamBots[i]];
				if (!bst || bst->state_Forced || bst->ctfState != CTFSTATE_NONE)
				{
					continue;
				}

				distSq = DistanceSquared(g_entities[teamBots[i]].client->ps.origin, carrierEnt->client->ps.origin);
				if (distSq < bestDist)
				{
					bestDist = distSq;
					bestBot = teamBots[i];
				}
			}

			if (bestBot == -1)
			{
				break;
			}

			botstates[bestBot]->ctfState = CTFSTATE_GUARDCARRIER;
			escortsAssigned++;
		}
	}

	//Fourth pass: keep a small defensive presence if enough bots exist.
	for (i = 0; i < numTeamBots && defendersAssigned < defendersWanted; i++)
	{
		bst = botstates[teamBots[i]];
		if (!bst || bst->state_Forced || bst->ctfState != CTFSTATE_NONE)
		{
			continue;
		}

		bst->ctfState = CTFSTATE_DEFENDER;
		defendersAssigned++;
	}

	//Final pass: anyone still unassigned attacks.
	for (i = 0; i < numTeamBots; i++)
	{
		bst = botstates[teamBots[i]];
		if (!bst || bst->state_Forced || bst->ctfState != CTFSTATE_NONE)
		{
			continue;
		}

		bst->ctfState = CTFSTATE_ATTACKER;
		attackersAssigned++;
	}

	if ((!isCTY && g_debugCTFBotRoles.integer) || (isCTY && g_debugCTYBotRoles.integer))
	{
		G_Printf("%s bot roles: team %s bots=%i returners=%i escort=%i defenders=%i attackers=%i ownDropped=%i enemyCarrier=%i\n",
			isCTY ? "CTY" : "CTF",
			(myTeam == TEAM_RED) ? "RED" : "BLUE", numTeamBots,
			returnersAssigned, escortsAssigned,
			defendersAssigned, attackersAssigned, ownFlagDropped ? 1 : 0,
			enemyHasOurFlag ? 1 : 0);
	}

	return qtrue;
}

//commander CTF AI - tell other bots in the so-called
//"squad" what to do.
void CommanderBotCTFAI(bot_state_t *bs)
{
	// Can be called defensively from higher-level logic; avoid null deref.
	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS) {
		return;
	}

	if (BotCTFTeamRoleAssignment(bs))
	{
		return;
	}

	int i = 0;
	gentity_t *ent;
	int squadmates = 0;
	gentity_t *squad[MAX_CLIENTS];
	int defendAttackPriority = 0; //0 == attack, 1 == defend
	int guardDefendPriority = 0; //0 == defend, 1 == guard
	int attackRetrievePriority = 0; //0 == retrieve, 1 == attack
	int myFlag = 0;
	int enemyFlag = 0;
	int enemyHasOurFlag = 0;
	int weHaveEnemyFlag = 0;
	int numOnMyTeam = 0;
	int numOnEnemyTeam = 0;
	int numAttackers = 0;
	int numDefenders = 0;

	// Style bias for how this commander allocates roles.
	// Keep BOT_DEFAULT as close as possible to base JKA behaviour.
	if (bs)
	{
		if (bs->settings.botType == BOT_AOTC)
		{
			// Battlefront-like: start with defense.
			defendAttackPriority = 1;
		}
		else if (bs->settings.botType == BOT_TAB)
		{
			// Force Unleashed-like: start with offense/pressure.
			defendAttackPriority = 0;
		}
		// BOT_HYBRID keeps the stock alternating pattern (starts offense).
	}

	if (level.clients[bs->client].sess.sessionTeam == TEAM_RED)
	{
		myFlag = PW_REDFLAG;
	}
	else
	{
		myFlag = PW_BLUEFLAG;
	}

	if (level.clients[bs->client].sess.sessionTeam == TEAM_RED)
	{
		enemyFlag = PW_BLUEFLAG;
	}
	else
	{
		enemyFlag = PW_REDFLAG;
	}

	while (i < MAX_CLIENTS)
	{
		ent = &g_entities[i];

		//[BotTweaks] UNIQUEFIXME - any reason for this?
		//if (ent && ent->client && ent->inuse)
		if (ent && ent->client)
		//[/BotTweaks] UNIQUEFIXME - any reason for this?
		{
			if (ent->client->ps.powerups[enemyFlag] && OnSameTeam(&g_entities[bs->client], ent))
			{
				weHaveEnemyFlag = 1;
			}
			else if (ent->client->ps.powerups[myFlag] && !OnSameTeam(&g_entities[bs->client], ent))
			{
				enemyHasOurFlag = 1;
			}

			if (OnSameTeam(&g_entities[bs->client], ent))
			{
				numOnMyTeam++;
			}
			else
			{
				numOnEnemyTeam++;
			}

			if (botstates[ent->s.number])
			{
				if (botstates[ent->s.number]->ctfState == CTFSTATE_ATTACKER ||
					botstates[ent->s.number]->ctfState == CTFSTATE_RETRIEVAL)
				{
					numAttackers++;
				}
				else
				{
					numDefenders++;
				}
			}
			else
			{ //assume real players to be attackers in our logic
				numAttackers++;
			}
		}
		i++;
	}

	i = 0;

	while (i < MAX_CLIENTS)
	{
		ent = &g_entities[i];

		if (ent && ent->client && botstates[i] && botstates[i]->squadLeader && botstates[i]->squadLeader->s.number == bs->client && i != bs->client)
		{
			squad[squadmates] = ent;
			squadmates++;
		}

		i++;
	}

	squad[squadmates] = &g_entities[bs->client];
	squadmates++;

	i = 0;

	if (enemyHasOurFlag && !weHaveEnemyFlag)
	{ //start off with an attacker instead of a retriever if we don't have the enemy flag yet so that they can't capture it first.
	  //after that we focus on getting our flag back.
		attackRetrievePriority = 1;
	}

	while (i < squadmates)
	{
		if (squad[i] && squad[i]->client && botstates[squad[i]->s.number])
		{
			if (botstates[squad[i]->s.number]->ctfState != CTFSTATE_GETFLAGHOME)
			{ //never tell a bot to stop trying to bring the flag to the base
				if (defendAttackPriority)
				{
					if (weHaveEnemyFlag)
					{
						if (guardDefendPriority)
						{
							botstates[squad[i]->s.number]->ctfState = CTFSTATE_GUARDCARRIER;
							guardDefendPriority = 0;
						}
						else
						{
							botstates[squad[i]->s.number]->ctfState = CTFSTATE_DEFENDER;
							guardDefendPriority = 1;
						}
					}
					else
					{
						botstates[squad[i]->s.number]->ctfState = CTFSTATE_DEFENDER;
					}
					defendAttackPriority = 0;
				}
				else
				{
					if (enemyHasOurFlag)
					{
						if (attackRetrievePriority)
						{
							botstates[squad[i]->s.number]->ctfState = CTFSTATE_ATTACKER;
							attackRetrievePriority = 0;
						}
						else
						{
							botstates[squad[i]->s.number]->ctfState = CTFSTATE_RETRIEVAL;
							attackRetrievePriority = 1;
						}
					}
					else
					{
						botstates[squad[i]->s.number]->ctfState = CTFSTATE_ATTACKER;
					}
					defendAttackPriority = 1;
				}
			}
			else if ((numOnMyTeam < 2 || !numAttackers) && enemyHasOurFlag)
			{ //I'm the only one on my team who will attack and the enemy has my flag, I have to go after him
				botstates[squad[i]->s.number]->ctfState = CTFSTATE_RETRIEVAL;
			}
		}

		i++;
	}
}

//similar to ctf ai, for siege
void CommanderBotSiegeAI(bot_state_t *bs)
{
	int i = 0;
	int squadmates = 0;
	int commanded = 0;
	int teammates = 0;
	gentity_t *squad[MAX_CLIENTS];
	gentity_t *ent;
	bot_state_t *bst;

	while (i < MAX_CLIENTS)
	{
		ent = &g_entities[i];

		if (ent && ent->client && OnSameTeam(&g_entities[bs->client], ent) && botstates[ent->s.number])
		{
			bst = botstates[ent->s.number];

			if (bst && !bst->isSquadLeader && !bst->state_Forced)
			{
				squad[squadmates] = ent;
				squadmates++;
			}
			else if (bst && !bst->isSquadLeader && bst->state_Forced)
			{ //count them as commanded
				commanded++;
			}
		}

		if (ent && ent->client && OnSameTeam(&g_entities[bs->client], ent))
		{
			teammates++;
		}

		i++;
	}
	
	if (!squadmates)
	{
		return;
	}

	//tell squad mates to do what I'm doing, up to half of team, let the other half make their own decisions
	i = 0;

	while (i < squadmates && squad[i])
	{
		bst = botstates[squad[i]->s.number];

		if (commanded > teammates/2)
		{
			break;
		}

		if (bst)
		{
			bst->state_Forced = bs->siegeState;
			bst->siegeState = bs->siegeState;
			commanded++;
		}

		i++;
	}
}

//teamplay ffa squad ai
void BotDoTeamplayAI(bot_state_t *bs)
{
	if (bs->state_Forced)
	{
		bs->teamplayState = bs->state_Forced;
	}

	if (bs->teamplayState == TEAMPLAYSTATE_REGROUP)
	{ //force to find a new leader
		bs->squadLeader = NULL;
		bs->isSquadLeader = 0;
	}
}


//Assign simple GT_TEAM roles to bots on the same team.  This is intentionally
//conservative: humans are never changed, player-forced bot orders are respected,
//and the existing teamplay commander logic remains the fallback when disabled.
static qboolean BotTeamRoleAssignment(bot_state_t *bs)
{
	int myTeam;
	int i;
	int teamBots[MAX_CLIENTS];
	int numTeamBots = 0;
	int attackersAssigned = 0;
	int defendersAssigned = 0;
	int supportAssigned = 0;
	int huntersAssigned = 0;
	int defendersWanted;
	int supportWanted;
	int huntersWanted;
	int lowHealthClient = -1;
	int lowHealth = 1000;
	int leaderClient = -1;
	int leaderScore = -999999;
	int enemyLeaderClient = -1;
	int enemyLeaderScore = -999999;
	gentity_t *ent;
	bot_state_t *bst;

	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS)
	{
		return qfalse;
	}

	if ((g_gametype.integer != GT_TEAM && g_gametype.integer != GT_COOPERATIVE) || !g_teamBotRoles.integer)
	{
		return qfalse;
	}

	ent = &g_entities[bs->client];
	if (!ent->client)
	{
		return qfalse;
	}

	myTeam = ent->client->sess.sessionTeam;
	if (myTeam != TEAM_RED && myTeam != TEAM_BLUE)
	{
		return qfalse;
	}

	//Do not churn roles every frame.  GT_TEAM has no hard objective state, so a
	//slower cadence keeps bots organized without making them twitchy.
	if (botTeamRoleUpdateTime[myTeam] > level.time)
	{
		return qtrue;
	}
	botTeamRoleUpdateTime[myTeam] = level.time + 8000 + Q_irand(0, 4000);

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		gentity_t *check = &g_entities[i];

		if (!check->inuse || !check->client ||
			check->client->pers.connected != CON_CONNECTED ||
			check->client->sess.sessionTeam == TEAM_SPECTATOR)
		{
			continue;
		}

		if (check->client->sess.sessionTeam == myTeam)
		{
			if (check->health > 0 && check->client->ps.persistant[PERS_SCORE] > leaderScore)
			{
				leaderScore = check->client->ps.persistant[PERS_SCORE];
				leaderClient = i;
			}

			if (check->health > 0 && check->health < lowHealth)
			{
				lowHealth = check->health;
				lowHealthClient = i;
			}

			if (botstates[i])
			{
				teamBots[numTeamBots++] = i;
			}
		}
		else if (check->health > 0 && check->client->ps.persistant[PERS_SCORE] > enemyLeaderScore)
		{
			enemyLeaderScore = check->client->ps.persistant[PERS_SCORE];
			enemyLeaderClient = i;
		}
	}

	if (!numTeamBots)
	{
		return qtrue;
	}

	defendersWanted = (numTeamBots >= 3) ? 1 : 0;
	supportWanted = (numTeamBots >= 4 && lowHealthClient >= 0 && lowHealth < 75) ? 1 : 0;
	huntersWanted = (numTeamBots >= 4 && enemyLeaderClient >= 0) ? 1 : 0;

	//First pass: clear old automatic assignments, but keep player-forced bot
	//orders intact.  Forced orders are how human team leaders override this.
	for (i = 0; i < numTeamBots; i++)
	{
		bst = botstates[teamBots[i]];
		if (!bst)
		{
			continue;
		}

		if (bst->state_Forced)
		{
			bst->teamplayState = bst->state_Forced;
			continue;
		}

		bst->teamplayState = TEAMPLAYSTATE_NONE;
		bst->squadLeader = NULL;
		bst->isSquadLeader = 0;
	}

	//Support: one bot helps the most injured teammate when a real need exists.
	if (supportWanted)
	{
		for (i = 0; i < numTeamBots; i++)
		{
			bst = botstates[teamBots[i]];
			if (!bst || bst->state_Forced || teamBots[i] == lowHealthClient)
			{
				continue;
			}

			bst->teamplayState = TEAMPLAYSTATE_ASSISTING;
			bst->squadLeader = &g_entities[lowHealthClient];
			supportAssigned++;
			break;
		}
	}

	//Defender: keep one bot close to the team's strongest active player.  GT_TEAM
	//has no base objective, so this behaves as a conservative bodyguard role.
	if (defendersWanted && leaderClient >= 0)
	{
		for (i = 0; i < numTeamBots; i++)
		{
			bst = botstates[teamBots[i]];
			if (!bst || bst->state_Forced || bst->teamplayState != TEAMPLAYSTATE_NONE || teamBots[i] == leaderClient)
			{
				continue;
			}

			bst->teamplayState = TEAMPLAYSTATE_FOLLOWING;
			bst->squadLeader = &g_entities[leaderClient];
			defendersAssigned++;
			break;
		}
	}

	//Hunter: one bot pressures the highest-scoring visible enemy candidate.  This
	//uses the existing revenge enemy path rather than adding new navigation code.
	if (huntersWanted)
	{
		for (i = 0; i < numTeamBots; i++)
		{
			bst = botstates[teamBots[i]];
			if (!bst || bst->state_Forced || bst->teamplayState != TEAMPLAYSTATE_NONE)
			{
				continue;
			}

			bst->revengeEnemy = &g_entities[enemyLeaderClient];
			huntersAssigned++;
			break;
		}
	}

	//Everything left unassigned behaves as a normal attacker/frontline bot.
	for (i = 0; i < numTeamBots; i++)
	{
		bst = botstates[teamBots[i]];
		if (!bst || bst->state_Forced || bst->teamplayState != TEAMPLAYSTATE_NONE)
		{
			continue;
		}
		attackersAssigned++;
	}

	if (g_debugTeamBotRoles.integer)
	{
		G_Printf("TEAM bot roles: team %s bots=%i support=%i defenders=%i hunters=%i attackers=%i lowHealth=%i enemyLeader=%i\n",
			(myTeam == TEAM_RED) ? "RED" : "BLUE", numTeamBots,
			supportAssigned, defendersAssigned, huntersAssigned, attackersAssigned,
			lowHealthClient, enemyLeaderClient);
	}

	return qtrue;
}

//like ctf and siege commander ai, instruct the squad
void CommanderBotTeamplayAI(bot_state_t *bs)
{
	int i = 0;
	int squadmates = 0;
	int teammates = 0;
	int teammate_indanger = -1;
	int teammate_helped = 0;
	int foundsquadleader = 0;
	int worsthealth = 50;
	gentity_t *squad[MAX_CLIENTS];
	gentity_t *ent;
	bot_state_t *bst;

	if (BotTeamRoleAssignment(bs))
	{
		return;
	}

	while (i < MAX_CLIENTS)
	{
		ent = &g_entities[i];

		if (ent && ent->client && OnSameTeam(&g_entities[bs->client], ent) && botstates[ent->s.number])
		{
			bst = botstates[ent->s.number];

			if (foundsquadleader && bst && bst->isSquadLeader)
			{ //never more than one squad leader
				bst->isSquadLeader = 0;
			}

			if (bst && !bst->isSquadLeader)
			{
				squad[squadmates] = ent;
				squadmates++;
			}
			else if (bst)
			{
				foundsquadleader = 1;
			}
		}

		if (ent && ent->client && OnSameTeam(&g_entities[bs->client], ent))
		{
			teammates++;

			if (ent->health < worsthealth)
			{
				teammate_indanger = ent->s.number;
				worsthealth = ent->health;
			}
		}

		i++;
	}
	
	if (!squadmates)
	{
		return;
	}

	i = 0;

	while (i < squadmates && squad[i])
	{
		bst = botstates[squad[i]->s.number];

		if (bst && !bst->state_Forced)
		{ //only order if this guy is not being ordered directly by the real player team leader
			if (teammate_indanger >= 0 && !teammate_helped)
			{ //send someone out to help whoever needs help most at the moment
				bst->teamplayState = TEAMPLAYSTATE_ASSISTING;
				bst->squadLeader = &g_entities[teammate_indanger];
				teammate_helped = 1;
			}
			else if ((teammate_indanger == -1 || teammate_helped) && bst->teamplayState == TEAMPLAYSTATE_ASSISTING)
			{ //no teammates need help badly, but this guy is trying to help them anyway, so stop
				bst->teamplayState = TEAMPLAYSTATE_FOLLOWING;
				bst->squadLeader = &g_entities[bs->client];
			}

			if (bs->squadRegroupInterval < level.time && Q_irand(1, 10) < 5)
			{ //every so often tell the squad to regroup for the sake of variation
				if (bst->teamplayState == TEAMPLAYSTATE_FOLLOWING)
				{
					bst->teamplayState = TEAMPLAYSTATE_REGROUP;
				}

				bs->isSquadLeader = 0;
				bs->squadCannotLead = level.time + 500;
				bs->squadRegroupInterval = level.time + Q_irand(45000, 65000);
			}
		}

		i++;
	}	
}

//pick which commander ai to use based on gametype
void CommanderBotAI(bot_state_t *bs)
{
	if (g_gametype.integer == GT_CTF || g_gametype.integer == GT_CTY)
	{
		CommanderBotCTFAI(bs);
	}
	else if (g_gametype.integer == GT_SIEGE)
	{
		CommanderBotSiegeAI(bs);
	}
	else if (g_gametype.integer == GT_TEAM || g_gametype.integer == GT_COOPERATIVE)
	{
		CommanderBotTeamplayAI(bs);
	}
	//[NewGameTypes][EnhanceImpliment]
	/*
	else if (g_gametype.integer == GT_SCENARIO)
	{
		CommanderBotTeamplayAI(bs);
	}
	*/
	//[/NewGameTypes]
}

//close range combat routines
void MeleeCombatHandling(bot_state_t *bs)
{
	vec3_t usethisvec;
	vec3_t downvec;
	vec3_t midorg;
	vec3_t a;
	vec3_t fwd;
	vec3_t mins, maxs;
	trace_t tr;
	int en_down;
	int me_down;
	int mid_down;

	if (!bs->currentEnemy)
	{
		return;
	}

	if (bs->currentEnemy->client)
	{
		VectorCopy(bs->currentEnemy->client->ps.origin, usethisvec);
	}
	else
	{
		VectorCopy(bs->currentEnemy->s.origin, usethisvec);
	}

	if (bs->meleeStrafeTime < level.time)
	{
		if (bs->meleeStrafeDir)
		{
			bs->meleeStrafeDir = 0;
		}
		else
		{
			bs->meleeStrafeDir = 1;
		}

		bs->meleeStrafeTime = level.time + Q_irand(500, 1800);
	}

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = -24;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 32;

	VectorCopy(usethisvec, downvec);
	downvec[2] -= 4096;

	trap_Trace(&tr, usethisvec, mins, maxs, downvec, -1, MASK_SOLID);

	en_down = (int)tr.endpos[2];

	VectorCopy(bs->origin, downvec);
	downvec[2] -= 4096;

	trap_Trace(&tr, bs->origin, mins, maxs, downvec, -1, MASK_SOLID);

	me_down = (int)tr.endpos[2];

	VectorSubtract(usethisvec, bs->origin, a);
	vectoangles(a, a);
	AngleVectors(a, fwd, NULL, NULL);

	midorg[0] = bs->origin[0] + fwd[0]*bs->frame_Enemy_Len/2;
	midorg[1] = bs->origin[1] + fwd[1]*bs->frame_Enemy_Len/2;
	midorg[2] = bs->origin[2] + fwd[2]*bs->frame_Enemy_Len/2;

	VectorCopy(midorg, downvec);
	downvec[2] -= 4096;

	trap_Trace(&tr, midorg, mins, maxs, downvec, -1, MASK_SOLID);

	mid_down = (int)tr.endpos[2];

	if (me_down == en_down &&
		en_down == mid_down)
	{
		VectorCopy(usethisvec, bs->goalPosition);
	}
}

//saber combat routines (it's simple, but it works)
void SaberCombatHandling(bot_state_t *bs)
{
	vec3_t usethisvec;
	vec3_t downvec;
	vec3_t midorg;
	vec3_t a;
	vec3_t fwd;
	vec3_t mins, maxs;
	trace_t tr;
	int en_down;
	int me_down;
	int mid_down;

	if (!bs->currentEnemy)
	{
		return;
	}

	if (bs->currentEnemy->client)
	{
		VectorCopy(bs->currentEnemy->client->ps.origin, usethisvec);
	}
	else
	{
		VectorCopy(bs->currentEnemy->s.origin, usethisvec);
	}

	if (bs->meleeStrafeTime < level.time)
	{
		if (bs->meleeStrafeDir)
		{
			bs->meleeStrafeDir = 0;
		}
		else
		{
			bs->meleeStrafeDir = 1;
		}

		bs->meleeStrafeTime = level.time + Q_irand(500, 1800);
	}

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = -24;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 32;

	VectorCopy(usethisvec, downvec);
	downvec[2] -= 4096;

	trap_Trace(&tr, usethisvec, mins, maxs, downvec, -1, MASK_SOLID);

	en_down = (int)tr.endpos[2];

	if (tr.startsolid || tr.allsolid)
	{
		en_down = 1;
		me_down = 2;
	}
	else
	{
		VectorCopy(bs->origin, downvec);
		downvec[2] -= 4096;

		trap_Trace(&tr, bs->origin, mins, maxs, downvec, -1, MASK_SOLID);

		me_down = (int)tr.endpos[2];

		if (tr.startsolid || tr.allsolid)
		{
			en_down = 1;
			me_down = 2;
		}
	}

	VectorSubtract(usethisvec, bs->origin, a);
	vectoangles(a, a);
	AngleVectors(a, fwd, NULL, NULL);

	midorg[0] = bs->origin[0] + fwd[0]*bs->frame_Enemy_Len/2;
	midorg[1] = bs->origin[1] + fwd[1]*bs->frame_Enemy_Len/2;
	midorg[2] = bs->origin[2] + fwd[2]*bs->frame_Enemy_Len/2;

	VectorCopy(midorg, downvec);
	downvec[2] -= 4096;

	trap_Trace(&tr, midorg, mins, maxs, downvec, -1, MASK_SOLID);

	mid_down = (int)tr.endpos[2];

	//RACC - Both over the same level of ground
	if (me_down == en_down &&
		en_down == mid_down)
	{
		//RACC - jump up if your enemy is in the air too.
		if (usethisvec[2] > (bs->origin[2]+32) &&
			bs->currentEnemy->client &&
			bs->currentEnemy->client->ps.groundEntityNum == ENTITYNUM_NONE)
		{
			bs->jumpTime = level.time + 100;
		}

		if (bs->frame_Enemy_Len > 128)
		{ //be ready to attack
			bs->saberDefending = 0;
			bs->saberDefendDecideTime = level.time + Q_irand(1000, 2000);
		}
		else
		{
			if (bs->saberDefendDecideTime < level.time)
			{
				if (bs->saberDefending)
				{
					bs->saberDefending = 0;
				}
				else
				{
					bs->saberDefending = 1;
				}

				bs->saberDefendDecideTime = level.time + Q_irand(500, 2000);
			}
		}

		if (bs->frame_Enemy_Len < 54)
		{
			VectorCopy(bs->origin, bs->goalPosition);
			bs->saberBFTime = 0;
		}
		else
		{
			VectorCopy(usethisvec, bs->goalPosition);
		}

		if (bs->currentEnemy && bs->currentEnemy->client)
		{
			if (!BG_SaberInSpecial(bs->currentEnemy->client->ps.saberMove) && bs->frame_Enemy_Len > 90 && bs->saberBFTime > level.time && bs->saberBTime > level.time && bs->beStill < level.time && bs->saberSTime < level.time)
			{
				bs->beStill = level.time + Q_irand(500, 1000);
				bs->saberSTime = level.time + Q_irand(1200, 1800);
			}
			else if (bs->currentEnemy->client->ps.weapon == WP_SABER && bs->frame_Enemy_Len < 80 && ((Q_irand(1, 10) < 8 && bs->saberBFTime < level.time) || bs->saberBTime > level.time || BG_SaberInKata(bs->currentEnemy->client->ps.saberMove) || bs->currentEnemy->client->ps.saberMove == LS_SPINATTACK || bs->currentEnemy->client->ps.saberMove == LS_SPINATTACK_DUAL))
			{
				vec3_t vs;
				vec3_t groundcheck;
				int idealDist;
				int checkIncr = 0;

				VectorSubtract(bs->origin, usethisvec, vs);
				VectorNormalize(vs);

				if (BG_SaberInKata(bs->currentEnemy->client->ps.saberMove) || bs->currentEnemy->client->ps.saberMove == LS_SPINATTACK || bs->currentEnemy->client->ps.saberMove == LS_SPINATTACK_DUAL)
				{
					idealDist = 256;
				}
				else
				{
					idealDist = 64;
				}

				while (checkIncr < idealDist)
				{
					bs->goalPosition[0] = bs->origin[0] + vs[0]*checkIncr;
					bs->goalPosition[1] = bs->origin[1] + vs[1]*checkIncr;
					bs->goalPosition[2] = bs->origin[2] + vs[2]*checkIncr;

					if (bs->saberBTime < level.time)
					{
						bs->saberBFTime = level.time + Q_irand(900, 1300);
						bs->saberBTime = level.time + Q_irand(300, 700);
					}

					VectorCopy(bs->goalPosition, groundcheck);

					groundcheck[2] -= 64;

					trap_Trace(&tr, bs->goalPosition, NULL, NULL, groundcheck, bs->client, MASK_SOLID);
					
					if (tr.fraction == 1.0f)
					{ //don't back off of a ledge
						VectorCopy(usethisvec, bs->goalPosition);
						break;
					}
					checkIncr += 64;
				}
			}
			else if (bs->currentEnemy->client->ps.weapon == WP_SABER && bs->frame_Enemy_Len >= 75)
			{
				bs->saberBFTime = level.time + Q_irand(700, 1300);
				bs->saberBTime = 0;
			}
		}

		/*AngleVectors(bs->viewangles, NULL, fwd, NULL);

		if (bs->meleeStrafeDir)
		{
			bs->goalPosition[0] += fwd[0]*16;
			bs->goalPosition[1] += fwd[1]*16;
			bs->goalPosition[2] += fwd[2]*16;
		}
		else
		{
			bs->goalPosition[0] -= fwd[0]*16;
			bs->goalPosition[1] -= fwd[1]*16;
			bs->goalPosition[2] -= fwd[2]*16;
		}*/
	}
	else if (bs->frame_Enemy_Len <= 56)
	{
		bs->doAttack = 1;
		bs->saberDefending = 0;
	}
}

//should we be "leading" our aim with this weapon? And if
//so, by how much?
float BotWeaponCanLead(bot_state_t *bs)
{
	int weap = bs->cur_ps.weapon;
	if (weap == WP_STUN_BATON)
	{
		return 0.45;
	}
	if (weap == WP_BRYAR_PISTOL)
	{
		return 0.5;
	}
	if (weap == WP_BLASTER)
	{
		return 0.35;
	}
	if (weap == WP_DISRUPTOR)
	{
		return 0.5;
	}
	if (weap == WP_BOWCASTER)
	{
		return 0.5;
	}
	if (weap == WP_REPEATER)
	{
		return 0.45;
	}
	if (weap == WP_DEMP2)
	{
		return 0.35;
	}
	if (weap == WP_FLECHETTE)
	{
		return 0.45;
	}
	if (weap == WP_ROCKET_LAUNCHER)
	{
		return 0.7;
	}
	if (weap == WP_CONCUSSION)
	{
		return 0.7;
	}

	if (weap == WP_THERMAL)
	{
		return 0.5;
	}
	if (weap == WP_TRIP_MINE)
	{
		return 0.5;
	}
	if (weap == WP_DET_PACK)
	{
		return 0.5;
	}
	if (weap == WP_BRYAR_OLD)
	{
		return 0.5;
	}

	//[NewWeapons][EnhanceImpliment]
	/*
	if (weap == WP_SBD_ARM)
	{
		return 0.35;
	}
	if (weap == WP_DKA_ARM)
	{
		return 0.35;
	}
	*/
	//[/NewWeapons]
	
	return 0;
}

//offset the desired view angles with aim leading in mind
void BotAimLeading(bot_state_t *bs, vec3_t headlevel, float leadAmount)
{
	//[BotTweaks]
	//Cleans up a bunch of type cast warnings and makes this more accurate at the same time.
	float x;
	//int x;
	//[/BotTweaks]
	vec3_t predictedSpot;
	vec3_t movementVector;
	vec3_t a, ang;
	float vtotal;

	if (!bs->currentEnemy ||
		!bs->currentEnemy->client)
	{
		return;
	}

	if (!bs->frame_Enemy_Len)
	{
		return;
	}

	vtotal = 0;

	if (bs->currentEnemy->client->ps.velocity[0] < 0)
	{
		vtotal += -bs->currentEnemy->client->ps.velocity[0];
	}
	else
	{
		vtotal += bs->currentEnemy->client->ps.velocity[0];
	}

	if (bs->currentEnemy->client->ps.velocity[1] < 0)
	{
		vtotal += -bs->currentEnemy->client->ps.velocity[1];
	}
	else
	{
		vtotal += bs->currentEnemy->client->ps.velocity[1];
	}

	if (bs->currentEnemy->client->ps.velocity[2] < 0)
	{
		vtotal += -bs->currentEnemy->client->ps.velocity[2];
	}
	else
	{
		vtotal += bs->currentEnemy->client->ps.velocity[2];
	}

	//G_Printf("Leadin target with a velocity total of %f\n", vtotal);

	VectorCopy(bs->currentEnemy->client->ps.velocity, movementVector);

	VectorNormalize(movementVector);

	x = bs->frame_Enemy_Len*leadAmount; //hardly calculated with an exact science, but it works

	if (vtotal > 400)
	{
		vtotal = 400;
	}

	if (vtotal)
	{
		x = (bs->frame_Enemy_Len*0.9)*leadAmount*(vtotal*0.0012); //hardly calculated with an exact science, but it works
	}
	else
	{
		x = (bs->frame_Enemy_Len*0.9)*leadAmount; //hardly calculated with an exact science, but it works
	}

	predictedSpot[0] = headlevel[0] + (movementVector[0]*x);
	predictedSpot[1] = headlevel[1] + (movementVector[1]*x);
	predictedSpot[2] = headlevel[2] + (movementVector[2]*x);

	VectorSubtract(predictedSpot, bs->eye, a);
	vectoangles(a, ang);
	VectorCopy(ang, bs->goalAngles);
}

//wobble our aim around based on our sk1llz
void BotAimOffsetGoalAngles(bot_state_t *bs)
{
	int i;
	float accVal;
	i = 0;

	if (bs->skills.perfectaim)
	{
		return;
	}

	if (bs->aimOffsetTime > level.time)
	{
		if (bs->aimOffsetAmtYaw)
		{
			bs->goalAngles[YAW] += bs->aimOffsetAmtYaw;
		}

		if (bs->aimOffsetAmtPitch)
		{
			bs->goalAngles[PITCH] += bs->aimOffsetAmtPitch;
		}
		
		while (i <= 2)
		{
			if (bs->goalAngles[i] > 360)
			{
				bs->goalAngles[i] -= 360;
			}

			if (bs->goalAngles[i] < 0)
			{
				bs->goalAngles[i] += 360;
			}

			i++;
		}
		return;
	}

	accVal = bs->skills.accuracy/bs->settings.skill;

	// Bot style: accuracy variance (lower accVal == more accurate).
	// Keep BOT_DEFAULT identical to stock behaviour.
	if (bs->settings.botType == BOT_AOTC)
	{
		accVal *= 0.75f;
	}
	else if (bs->settings.botType == BOT_HYBRID)
	{
		accVal *= 0.82f;
	}
	else if (bs->settings.botType == BOT_TAB)
	{
		accVal *= 0.90f;
	}


	if (bs->currentEnemy && BotMindTricked(bs->client, bs->currentEnemy->s.number))
	{ //having to judge where they are by hearing them, so we should be quite inaccurate here
		accVal *= 7;

		if (accVal < 30)
		{
			accVal = 30;
		}
	}

	if (bs->revengeEnemy && bs->revengeHateLevel &&
		bs->currentEnemy == bs->revengeEnemy)
	{ //bot becomes more skilled as anger level raises
		accVal = accVal/bs->revengeHateLevel;
	}

	if (bs->currentEnemy && bs->frame_Enemy_Vis)
	{ //assume our goal is aiming at the enemy, seeing as he's visible and all
		if (!bs->currentEnemy->s.pos.trDelta[0] &&
			!bs->currentEnemy->s.pos.trDelta[1] &&
			!bs->currentEnemy->s.pos.trDelta[2])
		{
			accVal = 0; //he's not even moving, so he shouldn't really be hard to hit.
		}
		else
		{
			accVal += accVal*0.25; //if he's moving he's this much harder to hit
		}

		if (g_entities[bs->client].s.pos.trDelta[0] ||
			g_entities[bs->client].s.pos.trDelta[1] ||
			g_entities[bs->client].s.pos.trDelta[2])
		{
			accVal += accVal*0.15; //make it somewhat harder to aim if we're moving also
		}
	}

	//[PlayerClasses][EnhanceImpliment]
	//if (mod_classes.integer == 2)
	//	accVal *= 0.15; // Much more accurate(smart) in GCLASS games...
	//[/PlayerClasses]

	if (accVal > 90)
	{
		accVal = 90;
	}
	if (accVal < 1)
	{
		accVal = 0;
	}

	if (!accVal)
	{
		bs->aimOffsetAmtYaw = 0;
		bs->aimOffsetAmtPitch = 0;
		return;
	}

	if (rand()%10 <= 5)
	{
		bs->aimOffsetAmtYaw = rand()%(int)accVal;
	}
	else
	{
		bs->aimOffsetAmtYaw = -(rand()%(int)accVal);
	}

	if (rand()%10 <= 5)
	{
		bs->aimOffsetAmtPitch = rand()%(int)accVal;
	}
	else
	{
		bs->aimOffsetAmtPitch = -(rand()%(int)accVal);
	}

	bs->aimOffsetTime = level.time + rand()%500 + 200;
}

// ============================================================================
// Thermal safety helpers (team damage / suicide avoidance)
// Keep this conservative: only used for WP_THERMAL decisions.
// ============================================================================

// Forward declaration (definition appears later in this file)
qboolean BotWeaponSelectable(bot_state_t *bs, int weapon);

#define BOT_THERMAL_FRIENDLY_SAFE_RADIUS 300.0f

static qboolean BotTeammateNearPoint(bot_state_t *bs, const vec3_t point, float radius)
{
    int i;
    int myTeam;
    float r2;
    vec3_t d;

    if (!g_entities[bs->client].client)
    {
        return qfalse;
    }

    myTeam = g_entities[bs->client].client->sess.sessionTeam;
    // In FFA there are no teammates to protect.
    if (myTeam == TEAM_FREE || myTeam == TEAM_SPECTATOR)
    {
        return qfalse;
    }

    r2 = radius * radius;

    for (i = 0; i < level.maxclients; i++)
    {
        gentity_t *ent;

        if (i == bs->client)
        {
            continue;
        }

        ent = &g_entities[i];

        if (!ent->inuse || !ent->client)
        {
            continue;
        }

        if (ent->health <= 0)
        {
            continue;
        }

        if (ent->client->sess.sessionTeam != myTeam)
        {
            continue;
        }

        VectorSubtract(ent->r.currentOrigin, point, d);
        if (VectorLengthSquared(d) <= r2)
        {
            return qtrue;
        }
    }

    return qfalse;
}

// Pick a safe non-explosive weapon to bail out of a bad thermal throw.
// This is only used as an emergency cancel and is intentionally simple.
static int BotPickSafeWeapon(bot_state_t *bs)
{
    if (BotWeaponSelectable(bs, WP_BLASTER))
        return WP_BLASTER;
    if (BotWeaponSelectable(bs, WP_BRYAR_PISTOL))
        return WP_BRYAR_PISTOL;
    if (BotWeaponSelectable(bs, WP_REPEATER))
        return WP_REPEATER;
    if (BotWeaponSelectable(bs, WP_DEMP2))
        return WP_DEMP2;
    if (BotWeaponSelectable(bs, WP_DISRUPTOR))
        return WP_DISRUPTOR;
    if (BotWeaponSelectable(bs, WP_BOWCASTER))
        return WP_BOWCASTER;
    if (BotWeaponSelectable(bs, WP_STUN_BATON))
        return WP_STUN_BATON;

    return 0;
}

// OBP R66: do not fire/cook standard splash weapons at suicidal ranges.
// If a safe ranged weapon is owned, request it immediately; otherwise simply
// withhold the shot and let R65 spacing create room.
static qboolean BotR66_BlockUnsafeExplosiveShot(bot_state_t *bs)
{
    float minSafeDist = 0.0f;

    if (!bs)
        return qfalse;

    if (bs->cur_ps.weapon == WP_THERMAL)
        minSafeDist = 520.0f;
    else if (bs->cur_ps.weapon == WP_ROCKET_LAUNCHER)
        minSafeDist = 384.0f;
    else
        return qfalse;

    if (bs->frame_Enemy_Len >= minSafeDist)
        return qfalse;

    // Do not interrupt a charge by simply dropping the button; weapon code can
    // interpret that as release. Prefer an explicit safe-weapon switch.
    {
        int safe = BotPickSafeWeapon(bs);
        if (safe && safe != bs->cur_ps.weapon)
            bs->forceWeaponSelect = safe;
    }

    bs->doAttack = 0;
    bs->doAltAttack = 0;
    return qtrue;
}


/*
 * OBP R94 burst-trigger hotfix:
 * Do not force a bot to keep ATTACK/ALT_ATTACK held merely because pmove has
 * one or two rounds left in a three-round burst.  Pmove already owns the
 * burst state and cancels it immediately when the relevant trigger is
 * released.  Bot decisions therefore remain free to release the trigger,
 * matching player input semantics.
 */

//do we want to alt fire with this weapon?
int ShouldSecondaryFire(bot_state_t *bs)
{
	int weap;
	int dif;
	float rTime;

	weap = bs->cur_ps.weapon;

	if (bs->cur_ps.ammo[weaponData[weap].ammoIndex] < weaponData[weap].altEnergyPerShot)
	{
		return 0;
	}

	if (bs->cur_ps.weaponstate == WEAPON_CHARGING_ALT && bs->cur_ps.weapon == WP_ROCKET_LAUNCHER)
	{
		float heldTime = (level.time - bs->cur_ps.weaponChargeTime);

		rTime = bs->cur_ps.rocketLockTime;

		if (rTime < 1)
		{
			rTime = bs->cur_ps.rocketLastValidTime;
		}

		if (heldTime > 5000)
		{ //just give up and release it if we can't manage a lock in 5 seconds
			return 2;
		}

		if (rTime > 0)
		{
			//[Linux] type cast g++ fix
			dif = (int) (( level.time - rTime ) / ( 1200.0f / 16.0f ));
			//dif = ( level.time - rTime ) / ( 1200.0f / 16.0f );
			//[/Linux]
			
			if (dif >= 10)
			{
				return 2;
			}
			else if (bs->frame_Enemy_Len > 250)
			{
				return 1;
			}
		}
		else if (bs->frame_Enemy_Len > 250)
		{
			return 1;
		}
	}
	else if ((bs->cur_ps.weaponstate == WEAPON_CHARGING_ALT) && (level.time - bs->cur_ps.weaponChargeTime) > bs->altChargeTime)
	{
		return 2;
	}
	else if (bs->cur_ps.weaponstate == WEAPON_CHARGING_ALT)
	{
		return 1;
	}

	if (weap == WP_BRYAR_PISTOL && bs->frame_Enemy_Len < 250)
	{
		return 1;
	}
	else if (weap == WP_BRYAR_OLD && bs->frame_Enemy_Len < 250)
	{
		return 1;
	}
	else if (weap == WP_REPEATER && bs->frame_Enemy_Len < 500 && bs->frame_Enemy_Len > 250)
	{
		return 1;
	}
	else if (weap == WP_FLECHETTE && bs->frame_Enemy_Len < 500 && bs->frame_Enemy_Len > 250)
	{
		return 1;
	}
	else if (weap == WP_BLASTER && bs->frame_Enemy_Len < 250)
	{
		return 1;
	}
	else if (weap == WP_DEMP2 && bs->frame_Enemy_Len < 250)
	{
		return 1;
	}
	else if (weap == WP_CONCUSSION && bs->frame_Enemy_Len < 500 && bs->frame_Enemy_Len > 250)
	{
		return 1;
	}
	else if (weap == WP_ROCKET_LAUNCHER && bs->frame_Enemy_Len > 250)
	{
		return 1;
	}
	else if (weap == WP_STUN_BATON  && bs->frame_Enemy_Len < 128)
	{
		return 1;
	}
	return 0;
}

//standard weapon combat routines
//RACC - This really only sets the attack buttons when appropiate.
int CombatBotAI(bot_state_t *bs, float thinktime)
{
	vec3_t eorg, a;
	int secFire;
	float fovcheck;

	if (!bs->currentEnemy)
	{
		return 0;
	}

	if (bs->currentEnemy->client)
	{
		VectorCopy(bs->currentEnemy->client->ps.origin, eorg);
	}
	else
	{
		VectorCopy(bs->currentEnemy->s.origin, eorg);
	}

	VectorSubtract(eorg, bs->eye, a);
	vectoangles(a, a);

	if (BotGetWeaponRange(bs) == BWEAPONRANGE_SABER)
	{
		if (bs->frame_Enemy_Len <= SABER_ATTACK_RANGE)
		{
			bs->doAttack = 1;
		}
	}
	else if (BotGetWeaponRange(bs) == BWEAPONRANGE_MELEE)
	{
		if (bs->frame_Enemy_Len <= MELEE_ATTACK_RANGE)
		{
			bs->doAttack = 1;
		}
	}
	else
	{
		// OBP R66: close-range rocket/thermal shots are worse than not shooting.
		// R65 positioning will simultaneously back the bot out to a useful range.
		if (BotR66_BlockUnsafeExplosiveShot(bs))
		{
			return 0;
		}

		if (bs->cur_ps.weapon == WP_THERMAL || bs->cur_ps.weapon == WP_ROCKET_LAUNCHER)
		{ //be careful with the hurty weapons
			fovcheck = 40;

			if (bs->cur_ps.weaponstate == WEAPON_CHARGING_ALT &&
				bs->cur_ps.weapon == WP_ROCKET_LAUNCHER)
			{ //if we're charging the weapon up then we can hold fire down within a normal fov
				fovcheck = 60;
			}
		}
		else
		{
			fovcheck = 60;
		}

		if (bs->cur_ps.weaponstate == WEAPON_CHARGING ||
			bs->cur_ps.weaponstate == WEAPON_CHARGING_ALT)
		{
			fovcheck = 160;
		}

		if (bs->frame_Enemy_Len < 128)
		{
			fovcheck *= 2;
		}

		if (InFieldOfVision(bs->viewangles, fovcheck, a))
		{
			if (bs->cur_ps.weapon == WP_THERMAL)
			{
				// Team safety: don't throw thermals into teammates.
				// Conservative approximation: treat the enemy position as the likely blast area.
				if (BotTeammateNearPoint(bs, eorg, BOT_THERMAL_FRIENDLY_SAFE_RADIUS))
				{
					// Always block thermal usage this frame when a teammate would be in the blast.
					bs->doAttack = 0;
					bs->doAltAttack = 0;

					// If we're already cooking a thermal, try to cancel by swapping to a safe weapon.
					// This is safer than "holding" indefinitely and risking a hand explosion.
					if (bs->cur_ps.weaponstate == WEAPON_CHARGING || bs->cur_ps.weaponstate == WEAPON_CHARGING_ALT)
					{
						int safe = BotPickSafeWeapon(bs);
						if (safe)
						{
							bs->forceWeaponSelect = safe;
						}
					}
					// Don't start cooking/throwing this frame.
					return 0;
				}
				else
				if (((level.time - bs->cur_ps.weaponChargeTime) < (bs->frame_Enemy_Len*2) &&
					(level.time - bs->cur_ps.weaponChargeTime) < 4000 &&
					bs->frame_Enemy_Len > 64) ||
					(bs->cur_ps.weaponstate != WEAPON_CHARGING &&
					bs->cur_ps.weaponstate != WEAPON_CHARGING_ALT))
				{
					if (bs->cur_ps.weaponstate != WEAPON_CHARGING && bs->cur_ps.weaponstate != WEAPON_CHARGING_ALT)
					{
						if (bs->frame_Enemy_Len > 512 && bs->frame_Enemy_Len < 800)
						{
							bs->doAltAttack = 1;
							//bs->doAttack = 1;
						}
						else
						{
							bs->doAttack = 1;
							//bs->doAltAttack = 1;
						}
					}

					if (bs->cur_ps.weaponstate == WEAPON_CHARGING)
					{
						bs->doAttack = 1;
					}
					else if (bs->cur_ps.weaponstate == WEAPON_CHARGING_ALT)
					{
						bs->doAltAttack = 1;
					}
				}
			}
			else
			{
				secFire = ShouldSecondaryFire(bs);

				if (bs->cur_ps.weaponstate != WEAPON_CHARGING_ALT &&
					bs->cur_ps.weaponstate != WEAPON_CHARGING)
				{
					bs->altChargeTime = Q_irand(500, 1000);
				}

				if (secFire == 1)
				{
					bs->doAltAttack = 1;
				}
				else if (!secFire)
				{
					if (bs->cur_ps.weapon != WP_THERMAL)
					{
						if (bs->cur_ps.weaponstate != WEAPON_CHARGING ||
							bs->altChargeTime > (level.time - bs->cur_ps.weaponChargeTime))
						{
							bs->doAttack = 1;
						}
					}
					else
					{
						bs->doAttack = 1;
					}
				}

				if (secFire == 2)
				{ //released a charge
					return 1;
				}
			}
		}
	}

	return 0;
}

//we messed up and got off the normal path, let's fall
//back to jumping around and turning in random
//directions off walls to see if we can get back to a
//good place.
int BotFallbackNavigation(bot_state_t *bs)
{
	vec3_t b_angle, fwd, trto, mins, maxs;
	trace_t tr;
	gentity_t *self = &g_entities[bs->client];
	const playerState_t *ps = &self->client->ps;

	// Losing the local waypoint must not seize an already committed ability,
	// scripted movement, mover ride or airborne steering.
	if (BotJetpackOwnsMovement(bs) || BotForceTraversalActive(bs) || BotGrappleTraversalActive(bs) ||
		ps->pm_type != PM_NORMAL || ps->groundEntityNum == ENTITYNUM_NONE ||
		(ps->groundEntityNum >= 0 && ps->groundEntityNum < ENTITYNUM_WORLD &&
			g_entities[ps->groundEntityNum].inuse && g_entities[ps->groundEntityNum].s.eType == ET_MOVER) ||
		(ps->pm_flags & (PMF_STUCK_TO_WALL | PMF_GRAPPLE_PULL)) ||
		(ps->userInt1 & LOCK_ALL_MASK) || (self->r.svFlags & SVF_ICARUS_FREEZE) ||
		self->next_roff_time > level.time || self->m_pVehicle || ps->m_iVehicleNum ||
		bs->forceMove_Forward || bs->forceMove_Right || bs->forceMove_Up)
		return 0;
	if (bs->wpCamping || (bs->currentEnemy && bs->frame_Enemy_Vis && bs->frame_Enemy_Len < 192.0f))
	{
		VectorCopy(bs->origin, bs->goalPosition);
		return 2; // A deliberate camp or close fight still owns positioning.
	}
	// No nearby/visible node can be a temporary routing gap, not an order
	// to stand indefinitely whenever an enemy is visible. Preserve the
	// strategic goal and take only a short, fully supported ground approach.
	// Temporary bodies remain solid and are handled by final crowd movement.
	if (bs->wpDestination && bs->wpDestination->inuse) {
		vec3_t direction, endpoint;
		VectorSubtract(bs->wpDestination->origin, bs->origin, direction);
		direction[2] = 0;
		const float distance = VectorNormalize(direction);
		if (distance > 1.0f && G_FindGroundPathAt(self, bs->origin, direction,
			fminf(distance, 64.0f), BOT_MAX_SAFE_DROP, endpoint)) {
			VectorCopy(endpoint, bs->goalPosition);
			return 1;
		}
	}

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = 0;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 32;

	bs->goalAngles[PITCH] = 0;
	bs->goalAngles[ROLL] = 0;

	VectorCopy(bs->goalAngles, b_angle);

	AngleVectors(b_angle, fwd, NULL, NULL);

	trto[0] = bs->origin[0] + fwd[0]*16;
	trto[1] = bs->origin[1] + fwd[1]*16;
	trto[2] = bs->origin[2] + fwd[2]*16;

	trap_Trace(&tr, bs->origin, mins, maxs, trto, ENTITYNUM_NONE, MASK_SOLID);

	if (tr.fraction == 1)
	{
		vec3_t dropEnd;
		trace_t trDrop;

		VectorCopy(trto, dropEnd);
		dropEnd[2] -= BOT_FATAL_DROP;
		trap_Trace(&trDrop, trto, NULL, NULL, dropEnd, bs->client, MASK_SOLID);

		if (trDrop.fraction == 1.0f)
		{
			bs->goalAngles[YAW] = rand()%360;
			return 0;
		}

		VectorCopy(trto, bs->goalPosition);
		return 1; //success!
	}
	else
	{
		bs->goalAngles[YAW] = rand()%360;
	}

	return 0;
}

int BotTryAnotherWeapon(bot_state_t *bs)
{ //out of ammo, resort to the first weapon we come across that has ammo
	int i;
	i = 1;

	//[NewWeapons][EnhancedImpliment]
	/*
	while (i < MAX_PLAYER_WEAPONS)
	{
		if (BotWeaponSelectable(bs, i))
	*/

	while (i < WP_NUM_WEAPONS)
	{
		if (BotWeaponSelectable(bs, i))
	//[NewWeapons][EnhancedImpliment]
		{
			bs->virtualWeapon = i;
			BotSelectWeapon(bs->client, i);
			//bs->cur_ps.weapon = i;
			//level.clients[bs->client].ps.weapon = i;
			return 1;
		}

		i++;
	}

	if (bs->cur_ps.weapon != 1 && bs->virtualWeapon != 1)
	{ //should always have this.. shouldn't we?
		bs->virtualWeapon = 1;
		BotSelectWeapon(bs->client, 1);
		//bs->cur_ps.weapon = 1;
		//level.clients[bs->client].ps.weapon = 1;
		return 1;
	}

	return 0;
}

//is this weapon available to us?
qboolean BotWeaponSelectable(bot_state_t *bs, int weapon)
{
	if (weapon == WP_NONE)
	{
		return qfalse;
	}

	if (weapon < WP_NONE || weapon >= WP_NUM_WEAPONS)
	{
		return qfalse;
	}

	if (bs->botWeaponWeights[weapon] <= 0 && weapon != WP_MELEE)
	{
		return qfalse;
	}

	//[NewWeapons][EnhancedImpliment]
	/*
	if (G_HasWeapon(bs->cur_ps.clientNum, weapon))
	{
		if (bs->cur_ps.ammo[weaponData[weapon].ammoIndex] >= weaponData[weapon].energyPerShot)
		{
			return qtrue;
		}
	}
	*/


	if (bs->cur_ps.ammo[weaponData[weapon].ammoIndex] >= weaponData[weapon].energyPerShot &&
		(bs->cur_ps.stats[STAT_WEAPONS] & (1 << weapon)))
	{
		return qtrue;
	}
	//[/NewWeapons][EnhancedImpliment]
	
	return qfalse;
}

/*
 * OBP R64: choose a real ranged fallback by the bot's configured weapon
 * weights.  The old saber-at-range fallback used a fixed if/else chain whose
 * first choice was WP_STUN_BATON, so a bot could put away its saber against a
 * distant gunner only to equip another melee weapon.
 */
static int BotBestWeightedRangedFallback(bot_state_t *bs)
{
	static const int rangedWeapons[] =
	{
		WP_BRYAR_PISTOL,
		WP_BLASTER,
		WP_DISRUPTOR,
		WP_BOWCASTER,
		WP_REPEATER,
		WP_DEMP2,
		WP_FLECHETTE,
		WP_ROCKET_LAUNCHER,
		WP_CONCUSSION,
		WP_BRYAR_OLD
	};
	int i;
	int bestWeapon = WP_NONE;
	int bestWeight = -1;

	if (!bs)
	{
		return WP_NONE;
	}

	for (i = 0; i < (int)(sizeof(rangedWeapons) / sizeof(rangedWeapons[0])); i++)
	{
		int weapon = rangedWeapons[i];
		int weight;

		if (!BotWeaponSelectable(bs, weapon))
		{
			continue;
		}

		/* Avoid point-blank explosive fallback choices. */
		if ((weapon == WP_ROCKET_LAUNCHER || weapon == WP_CONCUSSION) &&
			bs->currentEnemy && bs->frame_Enemy_Len < 384.0f)
		{
			continue;
		}

		weight = bs->botWeaponWeights[weapon];
		if (weight <= 0)
		{
			continue;
		}

		if (weight > bestWeight)
		{
			bestWeight = weight;
			bestWeapon = weapon;
		}
	}

	return bestWeapon;
}

static float BotSaberEngagementRange(const bot_state_t *bs)
{
	if (bs->settings.botType == BOT_AOTC)
	{
		return 128.0f; // Troopers keep their weighted ranged weapon outside melee pressure.
	}
	if (bs->settings.botType == BOT_TAB)
	{
		return 450.0f; // Force users commit to their available saber from farther away.
	}
	return 300.0f; // Hybrid and default retain the established transition distance.
}

//select the best weapon we can
int BotSelectIdealWeapon(bot_state_t *bs)
{
	int i;
	int bestweight = -1;
	int bestweapon = 0;

	i = 0;

	//[NewWeapons][EnhancedImpliment]
	/*
	while (i < MAX_PLAYER_WEAPONS)
	{
		if (G_HasWeapon(bs->cur_ps.clientNum, i))
		{
			if (bs->cur_ps.ammo[weaponData[i].ammoIndex] >= weaponData[i].energyPerShot && bs->botWeaponWeights[i] > bestweight)			
			{
				if (i == WP_THERMAL)
				{ //special case..
					if (bs->currentEnemy && bs->frame_Enemy_Len < 700)
					{
						bestweight = bs->botWeaponWeights[i];
						bestweapon = i;
					}
				}
				else
				{
					bestweight = bs->botWeaponWeights[i];
					bestweapon = i;
				}
			}
	*/

	while (i < WP_NUM_WEAPONS)
	{
		if (bs->botWeaponWeights[i] > 0 &&
			bs->cur_ps.ammo[weaponData[i].ammoIndex] >= weaponData[i].energyPerShot &&
			bs->botWeaponWeights[i] > bestweight &&
			(bs->cur_ps.stats[STAT_WEAPONS] & (1 << i)))
		{
			if (i == WP_THERMAL)
			{ //special case..
				if (bs->currentEnemy && bs->frame_Enemy_Len < 700)
				{
					bestweight = bs->botWeaponWeights[i];
					bestweapon = i;
				}
			}
			else
			{
				bestweight = bs->botWeaponWeights[i];
				bestweapon = i;
			}
	//[/NewWeapons][EnhancedImpliment]
		}

		i++;
	}

	if ( bs->currentEnemy && bs->frame_Enemy_Len < BotSaberEngagementRange(bs) &&
		(bestweapon == WP_BRYAR_PISTOL || bestweapon == WP_BLASTER || bestweapon == WP_BOWCASTER) &&
		BotWeaponSelectable(bs, WP_SABER) )
	{
		bestweapon = WP_SABER;
		bestweight = 1;
	}
	//[NewWeapons][EnhancedImpliment]
	/*
	else if ( bs->currentEnemy && bs->frame_Enemy_Len < 300 &&
		(bestweapon == WP_BRYAR_PISTOL || bestweapon == WP_BLASTER || bestweapon == WP_BOWCASTER) &&
		(bs->cur_ps.stats[STAT_WEAPONS4] & (1 << WP_SITH_SWORD)) )
	{
		bestweapon = WP_SITH_SWORD;
		bestweight = 1;
	}
	else if ( bs->currentEnemy && bs->frame_Enemy_Len < 300 &&
		(bestweapon == WP_BRYAR_PISTOL || bestweapon == WP_BLASTER || bestweapon == WP_BOWCASTER) &&
		(bs->cur_ps.stats[STAT_WEAPONS4] & (1 << WP_VIBROBLADE)) )
	{
		bestweapon = WP_VIBROBLADE;
		bestweight = 1;
	}
	*/
	//[/NewWeapons][EnhancedImpliment]
	
	if ( bs->currentEnemy && bs->frame_Enemy_Len > BotSaberEngagementRange(bs) &&
		bs->currentEnemy->client && bs->currentEnemy->client->ps.weapon != WP_SABER &&
		bestweapon == WP_SABER )
	{
		/*
		 * OBP R64: if a distant gunner makes the bot abandon the saber, select
		 * the best ranged weapon it actually owns according to its bot-file
		 * weights.  Never fall back from a saber to the stun baton at range.
		 */
		int rangedWeapon = BotBestWeightedRangedFallback(bs);

		if (rangedWeapon != WP_NONE)
		{
			bestweapon = rangedWeapon;
			bestweight = bs->botWeaponWeights[rangedWeapon];
		}
	}

	//assert(bs->cur_ps.weapon > 0 && bestweapon > 0);

	if (bestweight != -1 && bs->cur_ps.weapon != bestweapon && bs->virtualWeapon != bestweapon)
	{
		bs->virtualWeapon = bestweapon;
		BotSelectWeapon(bs->client, bestweapon);
		//bs->cur_ps.weapon = bestweapon;
		//level.clients[bs->client].ps.weapon = bestweapon;
		return 1;
	}

	if (bestweight == -1)
	{
		/*
		 * All bot-file weapon weights may legitimately be zero now.
		 * Do not choose an arbitrary zero-weight/base weapon, but also do
		 * not leave the bot in an invalid weapon state. Use its current
		 * valid weapon, or the defensive melee fallback if melee is owned.
		 */
		if (bs->cur_ps.weapon > WP_NONE && bs->cur_ps.weapon < WP_NUM_WEAPONS &&
			(bs->cur_ps.stats[STAT_WEAPONS] & (1 << bs->cur_ps.weapon)))
		{
			return 0;
		}

		if ((bs->cur_ps.stats[STAT_WEAPONS] & (1 << WP_MELEE)) &&
			bs->cur_ps.weapon != WP_MELEE && bs->virtualWeapon != WP_MELEE)
		{
			bs->virtualWeapon = WP_MELEE;
			BotSelectWeapon(bs->client, WP_MELEE);
			return 1;
		}

		return 0;
	}

	//assert(bs->cur_ps.weapon > 0);

	return 0;
}

//check/select the chosen weapon
int BotSelectChoiceWeapon(bot_state_t *bs, int weapon, int doselection)
{ //if !doselection then bot will only check if he has the specified weapon and return 1 (yes) or 0 (no)
	int i;
	int hasit = 0;

	if (!bs || weapon <= WP_NONE || weapon >= WP_NUM_WEAPONS)
	{
		return 0;
	}

	if (bs->botWeaponWeights[weapon] <= 0 && weapon != WP_MELEE)
	{
		return 0;
	}

	i = 0;

	//[NewWeapons][EnhancedImpliment]
	/*
	while (i < MAX_PLAYER_WEAPONS)
	{
		if (G_HasWeapon(bs->cur_ps.clientNum, i))
		{
			if (BG_Is_Staff_Weapon(bs->cur_ps.weapon) 
				|| (bs->cur_ps.ammo[weaponData[i].ammoIndex] > weaponData[i].energyPerShot && i == weapon) )			
			{
				hasit = 1;
				break;
			}
		}
	}
	*/
	
	while (i < WP_NUM_WEAPONS)
	{
		//[TABBot]
		//Fixing this so you can select zero ammo weapons (like the saber and melee weapons)
		if (bs->cur_ps.ammo[weaponData[i].ammoIndex] >= weaponData[i].energyPerShot &&
		//if (bs->cur_ps.ammo[weaponData[i].ammoIndex] > weaponData[i].energyPerShot &&
		//[TABBot]		
			i == weapon &&
			(bs->cur_ps.stats[STAT_WEAPONS] & (1 << i)))
		{
			hasit = 1;
			break;
	//[/NewWeapons]
		}

		i++;
	}

	if (hasit && bs->cur_ps.weapon != weapon && doselection && bs->virtualWeapon != weapon)
	{
		bs->virtualWeapon = weapon;
		BotSelectWeapon(bs->client, weapon);
		//bs->cur_ps.weapon = weapon;
		//level.clients[bs->client].ps.weapon = weapon;
		return 2;
	}

	if (hasit)
	{
		return 1;
	}

	return 0;
}


//[BotTweaks]
//This function is never used
/*
//override our standard weapon choice with a melee weapon
int BotSelectMelee(bot_state_t *bs)
{
	if (bs->cur_ps.weapon != 1 && bs->virtualWeapon != 1)
	{
		bs->virtualWeapon = 1;
		BotSelectWeapon(bs->client, 1);
		//bs->cur_ps.weapon = 1;
		//level.clients[bs->client].ps.weapon = 1;
		return 1;
	}

	return 0;
}
*/
//[/BotTweaks]

//See if we our in love with the potential bot.
int GetLoveLevel(bot_state_t *bs, bot_state_t *love)
{
	int i = 0;
	const char *lname = NULL;

	if (g_gametype.integer == GT_DUEL || g_gametype.integer == GT_FFA || g_gametype.integer == GT_POWERDUEL)
	{ //There is no love in 1-on-1
		return 0;
	}

	if (!bs || !love || !g_entities[love->client].client)
	{
		return 0;
	}

	if (!bs->lovednum)
	{
		return 0;
	}

	if (!bot_attachments.integer)
	{
		return 1;
	}

	lname = g_entities[love->client].client->pers.netname;

	if (!lname)
	{
		return 0;
	}

	while (i < bs->lovednum)
	{
		if (strcmp(bs->loved[i].name, lname) == 0)
		{
			return bs->loved[i].level;
		}

		i++;
	}

	return 0;
}

//Our loved one was killed. We must become infuriated!
void BotLovedOneDied(bot_state_t *bs, bot_state_t *loved, int lovelevel)
{
	if (!loved->lastHurt || !loved->lastHurt->client ||
		loved->lastHurt->s.number == loved->client)
	{
		return;
	}

	if (g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL || g_gametype.integer == GT_FFA)
	{ //There is no love in 1-on-1
		return;
	}

	if (!IsTeamplay())
	{
		if (lovelevel < 2)
		{
			return;
		}
	}
	else if (OnSameTeam(&g_entities[bs->client], loved->lastHurt))
	{ //don't hate teammates no matter what
		return;
	}

	if (loved->client == loved->lastHurt->s.number)
	{
		return;
	}

	if (bs->client == loved->lastHurt->s.number)
	{ //oops!
		return;
	}
	
	if (!bot_attachments.integer)
	{
		return;
	}

	if (!PassLovedOneCheck(bs, loved->lastHurt))
	{ //a loved one killed a loved one.. you cannot hate them
		bs->chatObject = loved->lastHurt;
		bs->chatAltObject = &g_entities[loved->client];
		BotDoChat(bs, "LovedOneKilledLovedOne", 0);
		return;
	}

	if (bs->revengeEnemy == loved->lastHurt)
	{
		if (bs->revengeHateLevel < bs->loved_death_thresh)
		{
			bs->revengeHateLevel++;

			if (bs->revengeHateLevel == bs->loved_death_thresh)
			{
				//broke into the highest anger level
				//CHAT: Hatred section
				bs->chatObject = loved->lastHurt;
				bs->chatAltObject = NULL;
				BotDoChat(bs, "Hatred", 1);
			}
		}
	}
	else if (bs->revengeHateLevel < bs->loved_death_thresh-1)
	{ //only switch hatred if we don't hate the existing revenge-enemy too much
		//CHAT: BelovedKilled section
		bs->chatObject = &g_entities[loved->client];
		bs->chatAltObject = loved->lastHurt;
		BotDoChat(bs, "BelovedKilled", 0);
		bs->revengeHateLevel = 0;
		bs->revengeEnemy = loved->lastHurt;
	}
}

void BotDeathNotify(bot_state_t *bs)
{ //in case someone has an emotional attachment to us, we'll notify them
	int i = 0;
	int ltest = 0;

	while (i < MAX_CLIENTS)
	{
		if (botstates[i] && botstates[i]->lovednum)
		{
			ltest = 0;
			while (ltest < botstates[i]->lovednum)
			{
				if (strcmp(level.clients[bs->client].pers.netname, botstates[i]->loved[ltest].name) == 0)
				{
					BotLovedOneDied(botstates[i], bs, botstates[i]->loved[ltest].level);
					break;
				}

				ltest++;
			}
		}

		i++;
	}
}

//perform strafe trace checks
void StrafeTracing(bot_state_t *bs)
{
	vec3_t mins, maxs;
	vec3_t right, rorg, drorg;
	trace_t tr;

	mins[0] = -15;
	mins[1] = -15;
	//mins[2] = -24;
	mins[2] = -22;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 32;

	AngleVectors(bs->viewangles, NULL, right, NULL);

	if (bs->meleeStrafeDir)
	{
		rorg[0] = bs->origin[0] - right[0]*32;
		rorg[1] = bs->origin[1] - right[1]*32;
		rorg[2] = bs->origin[2] - right[2]*32;
	}
	else
	{
		rorg[0] = bs->origin[0] + right[0]*32;
		rorg[1] = bs->origin[1] + right[1]*32;
		rorg[2] = bs->origin[2] + right[2]*32;
	}

	trap_Trace(&tr, bs->origin, mins, maxs, rorg, bs->client, MASK_SOLID);

	if (tr.fraction != 1)
	{
		bs->meleeStrafeDisable = level.time + Q_irand(500, 1500);
		//[BotTweak]
		//no need to do another trace when you already obstructed path
		return;
		//[/BotTweak]
	}

	VectorCopy(rorg, drorg);

	drorg[2] -= 32;

	trap_Trace(&tr, rorg, NULL, NULL, drorg, bs->client, MASK_SOLID);

	if (tr.fraction == 1)
	{ //this may be a dangerous ledge, so don't strafe over it just in case
		bs->meleeStrafeDisable = level.time + Q_irand(500, 1500);
	}
}

//doing primary weapon fire
int PrimFiring(bot_state_t *bs)
{
	if (bs->cur_ps.weaponstate != WEAPON_CHARGING &&
		bs->doAttack)
	{
		return 1;
	}

	if (bs->cur_ps.weaponstate == WEAPON_CHARGING &&
		!bs->doAttack)
	{
		return 1;
	}

	return 0;
}

//should we keep our primary weapon from firing?
int KeepPrimFromFiring(bot_state_t *bs)
{
	if (bs->cur_ps.weaponstate != WEAPON_CHARGING &&
		bs->doAttack)
	{
		bs->doAttack = 0;
	}

	if (bs->cur_ps.weaponstate == WEAPON_CHARGING &&
		!bs->doAttack)
	{
		bs->doAttack = 1;
	}

	return 0;
}

//doing secondary weapon fire
int AltFiring(bot_state_t *bs)
{
	//[SaberSys]
		if (bs->cur_ps.weaponstate != WEAPON_CHARGING_ALT &&
			(bs->doAltAttack || bs->doSaberThrow))
	{
		return 1;
	}

	if (bs->cur_ps.weaponstate == WEAPON_CHARGING_ALT &&
		!(bs->doAltAttack || bs->doSaberThrow))
	{
		return 1;
	}
	/*
	if (bs->cur_ps.weaponstate != WEAPON_CHARGING_ALT &&
		bs->doAltAttack)
	{
		return 1;
	}

	if (bs->cur_ps.weaponstate == WEAPON_CHARGING_ALT &&
		!bs->doAltAttack)
	{
		return 1;
	}
	*/
	//[/SaberSys]

	return 0;
}

//should we keep our alt from firing?
int KeepAltFromFiring(bot_state_t *bs)
{
	
	//[SaberSys]
	if (bs->cur_ps.weaponstate != WEAPON_CHARGING_ALT &&
		(bs->doAltAttack || bs->doSaberThrow))
	{
		bs->doAltAttack = 0;
		bs->doSaberThrow = 0;
	}

	if (bs->cur_ps.weaponstate == WEAPON_CHARGING_ALT &&
		!(bs->doAltAttack || bs->doSaberThrow))
	{
		bs->doAltAttack = 1;
	}
	/*
	if (bs->cur_ps.weaponstate != WEAPON_CHARGING_ALT &&
		bs->doAltAttack)
	{
		bs->doAltAttack = 0;
	}

	if (bs->cur_ps.weaponstate == WEAPON_CHARGING_ALT &&
		!bs->doAltAttack)
	{
		bs->doAltAttack = 1;
	}
	*/
	//[/SaberSys]

	return 0;
}

//Try not to shoot our friends in the back. Or in the face. Or anywhere, really.
gentity_t *CheckForFriendInLOF(bot_state_t *bs)
{
	vec3_t fwd;
	vec3_t trfrom, trto;
	vec3_t mins, maxs;
	gentity_t *trent;
	trace_t tr;

	//[BotTweaks] UNIQUEFIXME - this looks sloopy 
	//and unnessicary?  need this?
	/*
	if (bs->cur_ps.clientNum > MAX_GENTITIES || bs->cur_ps.clientNum < 0 || !bs || !bs->client || bs->client > MAX_GENTITIES || bs->client < 0)
		return NULL;
	*/
	//[/BotTweaks]

	mins[0] = -3;
	mins[1] = -3;
	mins[2] = -3;

	maxs[0] = 3;
	maxs[1] = 3;
	maxs[2] = 3;

	AngleVectors(bs->viewangles, fwd, NULL, NULL);

	VectorCopy(bs->eye, trfrom);

	trto[0] = trfrom[0] + fwd[0]*2048;
	trto[1] = trfrom[1] + fwd[1]*2048;
	trto[2] = trfrom[2] + fwd[2]*2048;

	trap_Trace(&tr, trfrom, mins, maxs, trto, bs->client, MASK_PLAYERSOLID);

	if (tr.fraction != 1 && tr.entityNum >= 0 && tr.entityNum < MAX_CLIENTS)
	{
		bot_state_t *friendBot;

		trent = &g_entities[tr.entityNum];

		if (trent->client)
		{
			if (IsTeamplay() && OnSameTeam(&g_entities[bs->client], trent))
			{
				return trent;
			}

			friendBot = BotAI_GetState(trent->s.number);
			if (friendBot && GetLoveLevel(bs, friendBot) > 1)
			{
				return trent;
			}
		}
	}

	return NULL;
}

void BotScanForLeader(bot_state_t *bs)
{ //bots will only automatically obtain a leader if it's another bot using this method.
	int i = 0;
	gentity_t *ent;

	if (bs->isSquadLeader)
	{
		return;
	}

	while (i < MAX_CLIENTS)
	{
		ent = &g_entities[i];

		if (ent && ent->client && botstates[i] && botstates[i]->isSquadLeader && bs->client != i)
		{
			if (OnSameTeam(&g_entities[bs->client], ent))
			{
				bs->squadLeader = ent;
				break;
			}
			if (GetLoveLevel(bs, botstates[i]) > 1 && !IsTeamplay())
			{ //ignore love status regarding squad leaders if we're in teamplay
				bs->squadLeader = ent;
				break;
			}
		}

		i++;
	}
}

//w3rd to the p33pz.
void BotReplyGreetings(bot_state_t *bs)
{
	int i = 0;
	int numhello = 0;

	while (i < MAX_CLIENTS)
	{
		if (botstates[i] &&
			botstates[i]->canChat &&
			i != bs->client)
		{
			botstates[i]->chatObject = &g_entities[bs->client];
			botstates[i]->chatAltObject = NULL;
			if (BotDoChat(botstates[i], "ResponseGreetings", 0))
			{
				numhello++;
			}
		}

		if (numhello > 3)
		{ //don't let more than 4 bots say hello at once
			return;
		}

		i++;
	}
}

//try to move in to grab a nearby flag
void CTFFlagMovement(bot_state_t *bs)
{
	int diddrop = 0;
	gentity_t *desiredDrop = NULL;
	vec3_t a, mins, maxs;
	trace_t tr;

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = -7;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 7;

	if (bs->wantFlag && (bs->wantFlag->flags & FL_DROPPED_ITEM))
	{
		if (bs->staticFlagSpot[0] == bs->wantFlag->s.pos.trBase[0] &&
			bs->staticFlagSpot[1] == bs->wantFlag->s.pos.trBase[1] &&
			bs->staticFlagSpot[2] == bs->wantFlag->s.pos.trBase[2])
		{
			VectorSubtract(bs->origin, bs->wantFlag->s.pos.trBase, a);

			if (VectorLength(a) <= BOT_FLAG_GET_DISTANCE)
			{
				VectorCopy(bs->wantFlag->s.pos.trBase, bs->goalPosition);
				return;
			}
			else
			{
				bs->wantFlag = NULL;
			}
		}
		else
		{
			bs->wantFlag = NULL;
		}
	}
	else if (bs->wantFlag)
	{
		bs->wantFlag = NULL;
	}

	if (flagRed && flagBlue)
	{
		if (bs->wpDestination == flagRed ||
			bs->wpDestination == flagBlue)
		{
			if (bs->wpDestination == flagRed && droppedRedFlag && (droppedRedFlag->flags & FL_DROPPED_ITEM) && droppedRedFlag->classname && strcmp(droppedRedFlag->classname, "freed") != 0)
			{
				desiredDrop = droppedRedFlag;
				diddrop = 1;
			}
			if (bs->wpDestination == flagBlue && droppedBlueFlag && (droppedBlueFlag->flags & FL_DROPPED_ITEM) && droppedBlueFlag->classname && strcmp(droppedBlueFlag->classname, "freed") != 0)
			{
				desiredDrop = droppedBlueFlag;
				diddrop = 1;
			}

			if (diddrop && desiredDrop)
			{
				VectorSubtract(bs->origin, desiredDrop->s.pos.trBase, a);

				if (VectorLength(a) <= BOT_FLAG_GET_DISTANCE)
				{
					trap_Trace(&tr, bs->origin, mins, maxs, desiredDrop->s.pos.trBase, bs->client, MASK_SOLID);

					if (tr.fraction == 1 || tr.entityNum == desiredDrop->s.number)
					{
						VectorCopy(desiredDrop->s.pos.trBase, bs->goalPosition);
						VectorCopy(desiredDrop->s.pos.trBase, bs->staticFlagSpot);
						return;
					}
				}
			}
		}
	}
}

static void BotObjectivePickupMovement(bot_state_t *bs)
{
	gentity_t *goal = NULL;
	wpobject_t *objectiveWaypoint = NULL;
	vec3_t delta, mins = {-15, -15, -7}, maxs = {15, 15, 7};
	trace_t tr;
	int team;

	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS)
	{
		return;
	}
	if (g_gametype.integer == GT_HOLOCRON)
	{
		const int number = botObjectiveEntityPlusOne[bs->client] - 1;
		if (number < 0 || number >= level.num_entities)
		{
			return;
		}
		goal = &g_entities[number];
		if (!BotHolocronAvailable(bs, goal))
		{
			BotClearObjectiveRoute(bs);
			return;
		}
		if (bs->wpDestination != botObjectiveWaypoint[bs->client])
		{
			return;
		}
	}
	else if (g_gametype.integer == GT_CTF || g_gametype.integer == GT_CTY)
	{
		team = level.clients[bs->client].sess.sessionTeam;
		if (team != TEAM_RED && team != TEAM_BLUE)
		{
			return;
		}
		if (bs->ctfState == CTFSTATE_GETFLAGHOME && CarryingCapObjective(bs))
		{
			goal = team == TEAM_RED ? eFlagRed : eFlagBlue;
			objectiveWaypoint = team == TEAM_RED ?
				(oFlagRed ? oFlagRed : flagRed) : (oFlagBlue ? oFlagBlue : flagBlue);
		}
		else if (bs->ctfState == CTFSTATE_ATTACKER)
		{
			goal = team == TEAM_RED ? eFlagBlue : eFlagRed;
			objectiveWaypoint = team == TEAM_RED ? flagBlue : flagRed;
		}
		if (!objectiveWaypoint || bs->wpDestination != objectiveWaypoint)
		{
			// An escape or recovery route has taken over. Do not steer it back
			// toward the nearby pickup just because the role remains unchanged.
			return;
		}
	}
	if (!goal || !goal->inuse || (goal->s.eFlags & EF_NODRAW) ||
		!(goal->r.contents & CONTENTS_TRIGGER))
	{
		return;
	}
	VectorSubtract(goal->r.currentOrigin, bs->origin, delta);
	if (VectorLengthSquared(delta) > BOT_FLAG_GET_DISTANCE * BOT_FLAG_GET_DISTANCE ||
		fabs(delta[2]) > 64.0f)
	{
		return;
	}
	// Final pickup approach only. Normal waypoint travel, elevator waiting and
	// BotDirectSafeMove still own the actual movement and cliff safety.
	trap_Trace(&tr, bs->origin, mins, maxs, goal->r.currentOrigin, bs->client, MASK_SOLID);
	if (tr.fraction == 1.0f || tr.entityNum == goal->s.number)
	{
		VectorCopy(goal->r.currentOrigin, bs->goalPosition);
	}
}

//see if we want to make our detpacks blow up
void BotCheckDetPacks(bot_state_t *bs)
{
	gentity_t *dp = NULL;
	gentity_t *myDet = NULL;
	vec3_t a;
	float enLen;
	float myLen;

	while ( (dp = G_Find( dp, FOFS(classname), "detpack") ) != NULL )
	{
		if (dp && dp->parent && dp->parent->s.number == bs->client)
		{
			myDet = dp;
			break;
		}
	}

	if (!myDet)
	{
		return;
	}

	if (!bs->currentEnemy || !bs->currentEnemy->client || !bs->frame_Enemy_Vis)
	{ //require the enemy to be visilbe just to be fair..

		//unless..
		if (bs->currentEnemy && bs->currentEnemy->client &&
			(level.time - bs->plantContinue) < 5000)
		{ //it's a fresh plant (within 5 seconds) so we should be able to guess
			goto stillmadeit;
		}
		return;
	}

stillmadeit:

	VectorSubtract(bs->currentEnemy->client->ps.origin, myDet->s.pos.trBase, a);
	enLen = VectorLength(a);

	VectorSubtract(bs->origin, myDet->s.pos.trBase, a);
	myLen = VectorLength(a);

	if (enLen > myLen)
	{
		return;
	}

	if (enLen < BOT_PLANT_BLOW_DISTANCE && OrgVisible(bs->currentEnemy->client->ps.origin, myDet->s.pos.trBase, bs->currentEnemy->s.number))
	{ //we could just call the "blow all my detpacks" function here, but I guess that's cheating.
		bs->plantKillEmAll = level.time + 500;
	}
}

//see if it would be beneficial at this time to use one of our inv items
int BotUseInventoryItem(bot_state_t *bs)
{
	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_SHIELD))
	{
		if (bs->currentEnemy && bs->frame_Enemy_Vis && bs->runningToEscapeThreat)
		{ //this will (hopefully) result in the bot placing the shield down while facing
		  //the enemy and running away
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_SHIELD, IT_HOLDABLE);
			goto wantuseitem;
		}
	}

	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_SENTRY_GUN))
	{
		if (bs->currentEnemy && bs->frame_Enemy_Vis && bs->runningToEscapeThreat)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_SENTRY_GUN, IT_HOLDABLE);
			goto wantuseitem;
		}
	}
	
	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))
	{
		if (bs->runningToEscapeThreat)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_JETPACK, IT_HOLDABLE);
			goto wantuseitem;
		}
		if (bs->iHaveNoIdeaWhereIAmGoing)
		{ 
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_JETPACK, IT_HOLDABLE);
			goto wantuseitem;
		}
		if (bs->cur_ps.groundEntityNum == ENTITYNUM_NONE)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_JETPACK, IT_HOLDABLE);
			goto wantuseitem;
		}
		
    if (bs->wpCurrent)
    {
        vec3_t toWP;
        float distToWP;

        VectorSubtract(bs->wpCurrent->origin, bs->origin, toWP);
        distToWP = VectorLength(toWP);

        if (bs->wpCurrent->origin[2] - bs->origin[2] > 128.0f &&
            distToWP < 512.0f)
        {
            bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_JETPACK, IT_HOLDABLE);
            goto wantuseitem;
        }
    }
	}
	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_GRAPPLE))
	{
		if (bs->runningToEscapeThreat)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_GRAPPLE, IT_HOLDABLE);
			goto wantuseitem;
		}
		if (bs->iHaveNoIdeaWhereIAmGoing)
		{ 
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_GRAPPLE, IT_HOLDABLE);
			goto wantuseitem;
		}
		if (bs->cur_ps.groundEntityNum == ENTITYNUM_NONE)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_GRAPPLE, IT_HOLDABLE);
			goto wantuseitem;
		}
	}		
	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_MEDPAC))
	{
		if (g_entities[bs->client].client->ps.stats[STAT_HEALTH] < g_entities[bs->client].client->ps.stats[STAT_MAX_HEALTH])
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_MEDPAC, IT_HOLDABLE);
			goto wantuseitem;
		}
	}
	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_SHIELDBOOSTER))
	{
		if (g_entities[bs->client].client->ps.stats[STAT_ARMOR] < g_entities[bs->client].client->ps.stats[STAT_MAX_ARMOR])
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_SHIELDBOOSTER, IT_HOLDABLE);
			goto wantuseitem;
		}
	}	
	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_SEEKER))
	{
		if (bs->currentEnemy && bs->frame_Enemy_Vis)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_SEEKER, IT_HOLDABLE);
			goto wantuseitem;
		}
	}
	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_SQUADTEAM))
	{
		if (bs->currentEnemy && bs->frame_Enemy_Vis)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_SQUADTEAM, IT_HOLDABLE);
			goto wantuseitem;
		}
	}	
	
	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_CLOAK))
	{
		if (bs->currentEnemy && bs->frame_Enemy_Vis)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_CLOAK, IT_HOLDABLE);
			goto wantuseitem;
		}
	}

	
	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_SPHERESHIELD))
	{
		if (bs->currentEnemy && bs->frame_Enemy_Vis)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_SPHERESHIELD, IT_HOLDABLE);
			goto wantuseitem;
		}
	}
	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_OVERLOAD))
	{
		if (bs->currentEnemy && bs->frame_Enemy_Vis)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_OVERLOAD, IT_HOLDABLE);
			goto wantuseitem;
		}
	}
	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_EWEB))
	{
		if (bs->currentEnemy && bs->frame_Enemy_Len > 128)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_EWEB, IT_HOLDABLE);
			goto wantuseitem;
		}
	}	

	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_FLAMETHROWER))
	{
		if (bs->currentEnemy && bs->frame_Enemy_Len < 256)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_FLAMETHROWER, IT_HOLDABLE);
			goto wantuseitem;
		}
	}
	if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_ELECTROSHOCKER))
	{
		if (bs->currentEnemy && bs->frame_Enemy_Len < 256)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_ELECTROSHOCKER, IT_HOLDABLE);
			goto wantuseitem;
		}
	}


	return 0;

wantuseitem:
	level.clients[bs->client].ps.stats[STAT_HOLDABLE_ITEM] = bs->cur_ps.stats[STAT_HOLDABLE_ITEM];

	return 1;
}

// Extra item "cover" for AOTC/HYBRID: if normal heuristics don't pick an item,
// pick something we already own (covers all holdables). Does NOT grant items.
static int BotStyle_SelectAnyHoldable(bot_state_t *bs)
{
	int bits;
	int tag;
	int itemIndex;
	qboolean hasEnemy;

	if (!bs) { return 0; }
	bits = bs->cur_ps.stats[STAT_HOLDABLE_ITEMS];
	if (!bits) { return 0; }

	hasEnemy = (bs->currentEnemy && bs->currentEnemy->client && bs->frame_Enemy_Vis) ? qtrue : qfalse;

	// Prefer sensible choices first (even if the normal BotUseInventoryItem() didn't trigger).
	if ((bits & (1 << HI_MEDPAC)) &&
		g_entities[bs->client].client &&
		g_entities[bs->client].client->ps.stats[STAT_HEALTH] < g_entities[bs->client].client->ps.stats[STAT_MAX_HEALTH])
	{
		bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_MEDPAC, IT_HOLDABLE);
		level.clients[bs->client].ps.stats[STAT_HOLDABLE_ITEM] = bs->cur_ps.stats[STAT_HOLDABLE_ITEM];
		return 1;
	}
	if ((bits & (1 << HI_SHIELDBOOSTER)) &&
		g_entities[bs->client].client &&
		g_entities[bs->client].client->ps.stats[STAT_ARMOR] < g_entities[bs->client].client->ps.stats[STAT_MAX_ARMOR])
	{
		bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag(HI_SHIELDBOOSTER, IT_HOLDABLE);
		level.clients[bs->client].ps.stats[STAT_HOLDABLE_ITEM] = bs->cur_ps.stats[STAT_HOLDABLE_ITEM];
		return 1;
	}

	if (hasEnemy)
	{
		// If we have an enemy, try offensive/defensive gadgets first.
		if (bits & (1 << HI_SEEKER)) { tag = HI_SEEKER; goto pick; }
		if (bits & (1 << HI_OVERLOAD)) { tag = HI_OVERLOAD; goto pick; }
		if (bits & (1 << HI_CLOAK)) { tag = HI_CLOAK; goto pick; }
		if (bits & (1 << HI_SPHERESHIELD)) { tag = HI_SPHERESHIELD; goto pick; }
		if (bits & (1 << HI_SHIELD)) { tag = HI_SHIELD; goto pick; }
		if (bits & (1 << HI_SENTRY_GUN)) { tag = HI_SENTRY_GUN; goto pick; }
		if (bits & (1 << HI_EWEB)) { tag = HI_EWEB; goto pick; }
		if (bits & (1 << HI_FLAMETHROWER)) { tag = HI_FLAMETHROWER; goto pick; }
		if (bits & (1 << HI_ELECTROSHOCKER)) { tag = HI_ELECTROSHOCKER; goto pick; }
	}

	// Fallback: pick *any* holdable bit we own that maps to a valid item index.
	for (tag = 0; tag < 32; tag++)
	{
		if (!(bits & (1 << tag)))
			continue;
		itemIndex = BG_GetItemIndexByTag(tag, IT_HOLDABLE);
		if (itemIndex > 0)
		{
			bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = itemIndex;
			level.clients[bs->client].ps.stats[STAT_HOLDABLE_ITEM] = bs->cur_ps.stats[STAT_HOLDABLE_ITEM];
			return 1;
		}
	}

	return 0;

pick:
	itemIndex = BG_GetItemIndexByTag(tag, IT_HOLDABLE);
	if (itemIndex > 0)
	{
		bs->cur_ps.stats[STAT_HOLDABLE_ITEM] = itemIndex;
		level.clients[bs->client].ps.stats[STAT_HOLDABLE_ITEM] = bs->cur_ps.stats[STAT_HOLDABLE_ITEM];
		return 1;
	}
	return 0;
}


//trace forward to see if we can plant a detpack or something
int BotSurfaceNear(bot_state_t *bs)
{
	trace_t tr;
	vec3_t fwd;

	AngleVectors(bs->viewangles, fwd, NULL, NULL);

	fwd[0] = bs->origin[0]+(fwd[0]*64);
	fwd[1] = bs->origin[1]+(fwd[1]*64);
	fwd[2] = bs->origin[2]+(fwd[2]*64);

	trap_Trace(&tr, bs->origin, NULL, NULL, fwd, bs->client, MASK_SOLID);

	if (tr.fraction != 1)
	{
		return 1;
	}

	return 0;
}

//could we block projectiles from the weapon potentially with a light saber?
int BotWeaponBlockable(int weapon)
{
	switch (weapon)
	{
					
	case WP_STUN_BATON:
	case WP_MELEE:
		return 0;
	//[NewWeapons][EnhancedImpliment]
	//case WP_ADV_DISRUPTOR:
	//[/NewWeapons][EnhancedImpliment]
   
	case WP_ROCKET_LAUNCHER:
		return 0;
	case WP_CONCUSSION:
		return 0;	
	case WP_THERMAL:
		return 0;
	case WP_TRIP_MINE:
		return 0;
	//[NewWeapons][EnhancedImpliment]
	//case WP_TRIP_MINE_2:
	//	return 0;
	//[/NewWeapons][EnhancedImpliment]
	case WP_DET_PACK:
		return 0;
	default:
		return 1;
	}
}

void Cmd_EngageDuel_f(gentity_t *ent);
void Cmd_ToggleSaber_f(gentity_t *ent);

//movement overrides
void Bot_SetForcedMovement(int bot, int forward, int right, int up)
{
	bot_state_t *bs;

	bs = BotAI_GetState(bot);

	if (!bs)
	{ //not a bot
		return;
	}

	if (forward != -1)
	{
		if (bs->forceMove_Forward)
		{
			bs->forceMove_Forward = 0;
		}
		else
		{
			bs->forceMove_Forward = forward;
		}
	}
	if (right != -1)
	{
		if (bs->forceMove_Right)
		{
			bs->forceMove_Right = 0;
		}
		else
		{
			bs->forceMove_Right = right;
		}
	}
	if (up != -1)
	{
		if (bs->forceMove_Up)
		{
			bs->forceMove_Up = 0;
		}
		else
		{
			bs->forceMove_Up = up;
		}
	}
}

extern qboolean WP_SaberCanTurnOffSomeBlades( saberInfo_t *saber );


qboolean TrySwitchWPBranch(bot_state_t* bs)
{
	int   bestIndex = -1;
	float bestScore = 9999999.0f;
	bot_nav_profile_t navp;
	int   i;
	const int prevCommit = (bs && bs->client >= 0 && bs->client < MAX_CLIENTS && botWPCommitUntil[bs->client] > 0)
		? botPrevWPCommitIndex[bs->client]
		: -1;
	const int destIndex = (bs && bs->wpDestination) ? bs->wpDestination->index : -1;

	if (!bs || !bs->wpCurrent || BotLiftRouteActive(bs))
		return qfalse;

	navp = BotNavProfile(bs);

	for (i = 0; i < bs->wpCurrent->neighbornum && i < MAX_NEIGHBOR_SIZE; i++)
	{
		int   testIndex;
		float score;
		float distToBot;
		float trail;

		testIndex = bs->wpCurrent->neighbors[i].num;

		if (testIndex < 0 || testIndex >= gWPNum)
			continue;
		if (!gWPArray[testIndex] || !gWPArray[testIndex]->inuse)
			continue;
		int direction = destIndex < 0 || testIndex == destIndex ? bs->wpDirection : testIndex > destIndex;
		if (!BotCanUseLink(bs, &bs->wpCurrent->neighbors[i], direction))
			continue;

		// Base score: local closeness (keeps switching responsive).
		distToBot = Distance(gWPArray[testIndex]->origin, bs->origin);
		score = distToBot;

		// BotType navigation flavour: cover bias + jump aversion (movement only).
		{
			const wpobject_t *wpN = gWPArray[testIndex];
			const int isCover = (wpN->flags & (WPFLAG_SNIPEORCAMP|WPFLAG_SNIPEORCAMPSTAND|WPFLAG_NOVIS)) ? 1 : 0;
			const int isJumpy = ((wpN->flags & WPFLAG_JUMP) || wpN->forceJumpTo) ? 1 : 0;

			if (isCover && navp.coverPreference != 0.0f)
				score -= navp.coverPreference * 160.0f;
			else if (!isCover && navp.coverPreference > 0.0f)
				score += navp.coverPreference * 60.0f;

			if (isJumpy && navp.jumpAversion != 0.0f)
				score += navp.jumpAversion * 220.0f;
		}


		// Avoid immediate backtracking (ping-pong) when there are other options.
		if (prevCommit != -1 && testIndex == prevCommit && bs->wpCurrent->neighbornum > 1)
		{
			score += navp.backtrackPenalty;
		}

		// If we have a destination, prefer neighbors that reduce trail distance to it.
		if (destIndex >= 0 && destIndex < gWPNum)
		{
			trail = TotalTrailDistance(testIndex, destIndex, bs);
			if (trail < 0)
				continue;
			if (trail > 0)
			{
				// Scale modestly so we don't overreact to occasional trail calc oddities.
				score += (float)trail * 0.35f;
			}
		}

		// TAB bots like direct lines to the destination; AOTC is ok taking safer indirect routes.
		if (destIndex >= 0 && destIndex < gWPNum && gWPArray[destIndex])
		{
			const float d2 = DistanceSquared(gWPArray[testIndex]->origin, gWPArray[destIndex]->origin);
			if (d2 < (1024.0f * 1024.0f))
			{
				vec3_t mins, maxs;
				mins[0] = mins[1] = -15; mins[2] = -1;
				maxs[0] = maxs[1] =  15; maxs[2] =  1;
				if (OrgVisibleBox(gWPArray[testIndex]->origin, mins, maxs, gWPArray[destIndex]->origin, bs->client))
				{
					if (bs->settings.botType == BOT_TAB)
						score -= 80.0f;
					else if (bs->settings.botType == BOT_AOTC)
						score += 40.0f;
				}
			}
		}

		if (score < bestScore)
		{
			bestScore = score;
			bestIndex = testIndex;
		}
	}

	if (bestIndex != -1)
	{
		if (destIndex >= 0 && bestIndex != destIndex)
			bs->wpDirection = bestIndex > destIndex;
		bs->wpCurrent = gWPArray[bestIndex];
		BotCommitToWaypoint(bs, bestIndex);
		return qtrue;
	}

	return qfalse;
}


//the main AI loop.
//please don't be too frightened.
// -----------------------------------------------------------------
// BOT type wrappers
// -----------------------------------------------------------------
// NOTE: These wrappers exist so we can keep a single shared AI core
// (StandardBotAI) while still allowing small behaviour "patches" for
// specific bot types. These patches must NOT modify or replace:
//   - bot skill assignment
//   - weapon/item/force weight tables
// Anything here should be purely tactical / moment-to-moment behaviour.

void TAB_StandardBotAI(bot_state_t *bs, float thinktime)
{
	// TAB bots: Jedi-like flavour is implemented via botType checks in
	// shared code (weapon thresholds, Force gating, saber behaviour, etc.).
	StandardBotAI(bs, thinktime);
}

void AOTC_StandardBotAI(bot_state_t *bs, float thinktime)
{
	// AOTC bots: Gunner-like flavour is implemented via botType checks in
	// shared code.
	StandardBotAI(bs, thinktime);
}

void HYBRID_StandardBotAI(bot_state_t *bs, float thinktime)
{
	// HYBRID bots: midpoint tuning in shared code.
	StandardBotAI(bs, thinktime);
}

void StandardBotAI(bot_state_t *bs, float thinktime)
{
	int wp, enemy;
	int desiredIndex;
	int goalWPIndex;
	int doingFallback = 0;
	int fjHalt;
	vec3_t a, ang, headlevel, eorg, noz_x, noz_y, dif, a_fo;
	float reaction;
	float stylePersonality = 1.0f;
	float bLeadAmount;
	int meleestrafe = 0;
	int useTheForce = 0;
	int forceHostile = 0;
	int cBAI = 0;
	gentity_t *friendInLOF = 0;
	float mLen;
	int visResult = 0;
	int selResult = 0;
	int mineSelect = 0;
	int detSelect = 0;
	vec3_t preFrameGAngles;
	gclient_t *client = g_entities[bs->cur_ps.clientNum].client;
	BotUpdateLiftVisit(bs);
	BotDropInvalidVehicleEnemy(bs);

	//RACC - Shut down AI if doing bot routing editting.
	if (gDeactivated)
	{
		bs->wpCurrent = NULL;
		bs->currentEnemy = NULL;
		bs->wpDestination = NULL;
		bs->wpDirection = 0;
		return;
	}

	//RACC - Shut down AI if spectating.
	if (g_entities[bs->client].inuse &&
		g_entities[bs->client].client &&
		g_entities[bs->client].client->sess.sessionTeam == TEAM_SPECTATOR)
	{
		bs->wpCurrent = NULL;
		bs->currentEnemy = NULL;
		bs->wpDestination = NULL;
		bs->wpDirection = 0;
		return;
	}

	// Per-bot style variance (never affects weights/loadouts).
	stylePersonality = BotStyle_GetPersonalityScalar(bs);


#ifndef FINAL_BUILD
	if (bot_getinthecarrr.integer)
	{ //stupid vehicle debug, I tire of having to connect another client to test passengers.
		gentity_t *botEnt = &g_entities[bs->client];

		if (botEnt->inuse && botEnt->client && botEnt->client->ps.m_iVehicleNum)
		{ //in a vehicle, so...
			bs->noUseTime = level.time + 5000;

			if (bot_getinthecarrr.integer != 2)
			{
				BotDirectSafeButtonMove(bs, ACTION_MOVEFORWARD);

				if (bot_getinthecarrr.integer == 3)
				{ //use alt fire
					trap_EA_Alt_Attack(bs->client);
				}
			}
		}
		else
		{ //find one, get in
			int i = 0;
			gentity_t *vehicle = NULL;
			//find the nearest, manned vehicle
			while (i < MAX_GENTITIES)
			{
				vehicle = &g_entities[i];

				if (vehicle->inuse && vehicle->client && vehicle->s.eType == ET_NPC &&
					vehicle->s.NPC_class == CLASS_VEHICLE && vehicle->m_pVehicle &&
					(vehicle->client->ps.m_iVehicleNum || bot_getinthecarrr.integer == 2))
				{ //ok, this is a vehicle, and it has a pilot/passengers
					break;
				}
				i++;
			}
			if (i != MAX_GENTITIES && vehicle)
			{ //broke before end so we must've found something
				vec3_t v;

				VectorSubtract(vehicle->client->ps.origin, bs->origin, v);
				VectorNormalize(v);
				vectoangles(v, bs->goalAngles);
				MoveTowardIdealAngles(bs);
				trap_EA_Move(bs->client, v, 5000.0f);

				if (bs->noUseTime < (level.time-400))
				{
					bs->noUseTime = level.time + 500;
				}
			}
		}

		return;
	}
#endif

	if (bot_forgimmick.integer)
	{
		bs->wpCurrent = NULL;
		bs->currentEnemy = NULL;
		bs->wpDestination = NULL;
		bs->wpDirection = 0;

		if (bot_forgimmick.integer == 2)
		{ //for debugging saber stuff, this is handy
			trap_EA_Attack(bs->client);
		}

		if (bot_forgimmick.integer == 3)
		{ //for testing cpu usage moving around rmg terrain without AI
			vec3_t mdir;

			VectorSubtract(bs->origin, vec3_origin, mdir);
			VectorNormalize(mdir);
			trap_EA_Attack(bs->client);
			trap_EA_Move(bs->client, mdir, 5000);
		}

		if (bot_forgimmick.integer == 4)
		{ //constantly move toward client 0
			if (g_entities[0].client && g_entities[0].inuse)
			{
				vec3_t mdir;

				VectorSubtract(g_entities[0].client->ps.origin, bs->origin, mdir);
				VectorNormalize(mdir);
				trap_EA_Move(bs->client, mdir, 5000);
			}
		}

		if (bs->forceMove_Forward)
		{
			if (bs->forceMove_Forward > 0)
			{
				BotDirectSafeButtonMove(bs, ACTION_MOVEFORWARD);
			}
			else
			{
				BotDirectSafeButtonMove(bs, ACTION_MOVEBACK);
			}
		}
		if (bs->forceMove_Right)
		{
			if (bs->forceMove_Right > 0)
			{
				BotDirectSafeButtonMove(bs, ACTION_MOVERIGHT);
			}
			else
			{
				BotDirectSafeButtonMove(bs, ACTION_MOVELEFT);
			}
		}
		if (bs->forceMove_Up)
		{
			trap_EA_Jump(bs->client);
		}
		return;
	}

	if (!bs->lastDeadTime)
	{ //just spawned in?
		bs->lastDeadTime = level.time;
	}

	if (g_entities[bs->client].health < 1)
	{
		bs->lastDeadTime = level.time;
		memset(&botLiftDetours[bs->client], 0, sizeof(botLiftDetours[bs->client]));
		memset(&botWaypointPassProbes[bs->client], 0, sizeof(botWaypointPassProbes[bs->client]));
		memset(&botGroundEntryProbes[bs->client], 0, sizeof(botGroundEntryProbes[bs->client]));
		memset(&botRouteProgress[bs->client], 0, sizeof(botRouteProgress[bs->client]));
		bs->liftWaitWaypoint = NULL;
		bs->liftWaitUntil = bs->liftDetourTime = 0;

		if (!bs->deathActivitiesDone && bs->lastHurt && bs->lastHurt->client && bs->lastHurt->s.number != bs->client)
		{
			BotDeathNotify(bs);
			if (PassLovedOneCheck(bs, bs->lastHurt))
			{
				//CHAT: Died
				bs->chatObject = bs->lastHurt;
				bs->chatAltObject = NULL;
				BotDoChat(bs, "Died", 0);
			}
			else if (!PassLovedOneCheck(bs, bs->lastHurt) &&
				BotAI_GetState(bs->lastHurt->s.number) &&
				PassLovedOneCheck(BotAI_GetState(bs->lastHurt->s.number), &g_entities[bs->client]))
			{ //killed by a bot that I love, but that does not love me
				bs->chatObject = bs->lastHurt;
				bs->chatAltObject = NULL;
				BotDoChat(bs, "KilledOnPurposeByLove", 0);
			}

			bs->deathActivitiesDone = 1;
		}
		
		bs->wpCurrent = NULL;
		bs->currentEnemy = NULL;
		bs->wpDestination = NULL;
		bs->wpCamping = NULL;
		bs->wpCampingTo = NULL;
		bs->wpStoreDest = NULL;
		bs->wpDestIgnoreTime = 0;
		bs->wpDestSwitchTime = 0;
		bs->wpSeenTime = 0;
		bs->wpDirection = 0;

		//RACC - Try to respawn if you're done talking.
		if (rand()%10 < 5 &&
			(!bs->doChat || bs->chatTime < level.time))
		{
			trap_EA_Attack(bs->client);
		}
		return;
	}

	if(BG_InLedgeMove(bs->cur_ps.legsAnim))
	{//we're in a ledge move, just pull up for now
		BotDirectSafeButtonMove(bs, ACTION_MOVEFORWARD);
		return;
	}



	if (bs->cur_ps.weapon == WP_SABER &&
		g_entities[bs->client].client->saber[0].model[0] &&
		g_entities[bs->client].client->saber[1].model[0])
	{
		// Dual sabers
		if (g_entities[bs->client].client->ps.fd.saberAnimLevel != SS_DUAL)
		{
			Cmd_SaberAttackCycle_f(&g_entities[bs->client]);
		}
	}
	else if (bs->cur_ps.weapon == WP_SABER &&
		g_entities[bs->client].client->saber[0].numBlades > 1 &&
		WP_SaberCanTurnOffSomeBlades(&g_entities[bs->client].client->saber[0]))
	{
		// Staff saber
		if (g_entities[bs->client].client->ps.fd.saberAnimLevel != SS_STAFF)
		{
			Cmd_SaberAttackCycle_f(&g_entities[bs->client]);
		}
	}
	else
	{
		int targetStance = Bot_SelectSingleSaberCombatStyle(bs);

		if (g_entities[bs->client].client->ps.fd.saberAnimLevel != targetStance)
		{
			Cmd_SaberAttackCycle_f(&g_entities[bs->client]);
		}
	}




	if(bs->cur_ps.saberLockTime > level.time)
	{//bot is in a saber lock
		//bots cheat by knowing their enemy's DP level, if they're low on DP, try to super break finish them.
		if(g_entities[bs->cur_ps.saberLockEnemy].client->ps.stats[STAT_DODGE] < 50)
		{
			trap_EA_Attack(bs->client);
		}
		return;
	}	
	VectorCopy(bs->goalAngles, preFrameGAngles);

	bs->doAttack = 0;
	bs->doAltAttack = 0;
	//[SaberSys]
	bs->doSaberThrow = 0;
	//[/SaberSys]
	//reset the attack states

	if (bs->isSquadLeader)
	{
		CommanderBotAI(bs);
	}
	else
	{
		BotDoTeamplayAI(bs);
	}

	if (!bs->currentEnemy)
	{
		bs->frame_Enemy_Vis = 0;
	}

	//RACC - revenge Enemy became inactive.
// Assuming 'clientConnected_t' and 'connstate_t' are different enums,
// explicitly cast to the same type to avoid comparison issues.

	if ((bs->revengeEnemy && bs->revengeEnemy->client && bs->revengeEnemy->s.eType != ET_NPC &&
		bs->revengeEnemy->client->pers.connected != CON_CONNECTED))
	{
		bs->revengeEnemy = NULL;
		bs->revengeHateLevel = 0;
	}

	// RACC - current enemy became inactive
	if ((bs->currentEnemy && bs->currentEnemy->client && bs->currentEnemy->s.eType != ET_NPC &&
		bs->currentEnemy->client->pers.connected != CON_CONNECTED))
	{
		bs->currentEnemy = NULL;
	}


	fjHalt = 0;

	//RACC - Do the Force Powers Thing.
#ifndef FORCEJUMP_INSTANTMETHOD
	if (bs->forceJumpChargeTime > level.time)
	{
			if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))
		{
			client->jetPackOn = qtrue;
				client->ps.pm_type = PM_JETPACK;
				bs->cur_ps.eFlags |= EF_JETPACK;
			bs->cur_ps.eFlags |= EF_JETPACK_ACTIVE;
			bs->cur_ps.eFlags |= EF_JETPACK_FLAMING;
			bs->jumpHoldTime = ((bs->forceJumpChargeTime - level.time)/2) + level.time;
		}
		useTheForce = 1;
		forceHostile = 0;
	}

	if (bs->currentEnemy && bs->currentEnemy->client && bs->frame_Enemy_Vis && bs->forceJumpChargeTime < level.time)
#else
	if (bs->currentEnemy && bs->currentEnemy->client && bs->frame_Enemy_Vis)
#endif
	{
		VectorSubtract(bs->currentEnemy->client->ps.origin, bs->eye, a_fo);
		vectoangles(a_fo, a_fo);
		

		//do this above all things
		if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_PUSH)) && BotForceActionAvailable(bs, FP_PUSH)) && (bs->doForcePush > level.time || bs->cur_ps.fd.forceGripBeingGripped > level.time) && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_PUSH]][FP_PUSH] /*&& InFieldOfVision(bs->viewangles, 50, a_fo)*/)
		{
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_PUSH;
			useTheForce = 1;
			forceHostile = 1;
		}
			  //in order of priority top to bottom
		else if (BotNeedsHealing(bs) && BotForceActionAvailable(bs, FP_HEAL)
					&& (bs->cur_ps.fd.forcePowersKnown & (1 << FP_HEAL)) 
					&& level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_HEAL]][FP_HEAL] )
		{
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_HEAL;
			useTheForce = 1;
			forceHostile = 0;
		}
		else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_TELEPATHY)) && BotForceActionAvailable(bs, FP_TELEPATHY)) && bs->frame_Enemy_Len < MAX_TRICK_DISTANCE && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_TELEPATHY]][FP_TELEPATHY] && InFieldOfVision(bs->viewangles, 50, a_fo) && !(bs->currentEnemy->client->ps.fd.forcePowersActive & (1 << FP_SEE)))
		{
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_TELEPATHY;
			useTheForce = 1;
			forceHostile = 1;
		}
		else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_TEAM_HEAL)) && BotForceActionAvailable(bs, FP_TEAM_HEAL)) && bs->frame_Enemy_Len < MAX_STASIS_DISTANCE && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_TEAM_HEAL]][FP_TEAM_HEAL] && InFieldOfVision(bs->viewangles, 50, a_fo) )
		{
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_TEAM_HEAL;
			useTheForce = 1;
			forceHostile = 1;
		}
		else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_PROTECT)) && BotForceActionAvailable(bs, FP_PROTECT) && !(bs->cur_ps.fd.forcePowersActive & (1 << FP_PROTECT)))  && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_PROTECT]][FP_PROTECT] )
		{
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_PROTECT;
			useTheForce = 1;
			forceHostile = 0;
		}
		else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_ABSORB)) && BotForceActionAvailable(bs, FP_ABSORB) && !(bs->cur_ps.fd.forcePowersActive & (1 << FP_ABSORB))) && bs->cur_ps.fd.forceGripCripple &&
					 level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_ABSORB]][FP_ABSORB])
		{ //absorb to get out
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_ABSORB;
			useTheForce = 1;
			forceHostile = 0;
		}
		else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_ABSORB)) && BotForceActionAvailable(bs, FP_ABSORB) && !(bs->cur_ps.fd.forcePowersActive & (1 << FP_ABSORB))) && bs->cur_ps.electrifyTime >= level.time &&
					 level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_ABSORB]][FP_ABSORB])
		{ //absorb lightning
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_ABSORB;
			useTheForce = 1;
			forceHostile = 0;
		}
		else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_ABSORB)) && BotForceActionAvailable(bs, FP_ABSORB) && !(bs->cur_ps.fd.forcePowersActive & (1 << FP_ABSORB))) && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_ABSORB]][FP_ABSORB] )
		{
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_ABSORB;
			useTheForce = 1;
			forceHostile = 0;
		}
		else if (g_entities[bs->entitynum].health <= 999
					&& ((bs->cur_ps.fd.forcePowersKnown & (1 << FP_DRAIN)) && BotForceActionAvailable(bs, FP_DRAIN)) && bs->frame_Enemy_Len < MAX_DRAIN_DISTANCE && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_DRAIN]][FP_DRAIN] && InFieldOfVision(bs->viewangles, 50, a_fo)  )
		{
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_DRAIN;
			useTheForce = 1;
			forceHostile = 1;
		}
		else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_LIGHTNING)) && BotForceActionAvailable(bs, FP_LIGHTNING)) && bs->frame_Enemy_Len < FORCE_LIGHTNING_RADIUS && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_LIGHTNING]][FP_LIGHTNING] && InFieldOfVision(bs->viewangles, 50, a_fo))
		{
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_LIGHTNING;
			useTheForce = 1;
			forceHostile = 1;
		}
		else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_TEAM_FORCE)) && BotForceActionAvailable(bs, FP_TEAM_FORCE)) && bs->frame_Enemy_Len < FORCE_DESTRUCTION_RADIUS && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_TEAM_FORCE]][FP_TEAM_FORCE] && InFieldOfVision(bs->viewangles, 50, a_fo))
		{
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_TEAM_FORCE;
			useTheForce = 1;
			forceHostile = 1;
		}
		else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_GRIP)) && BotForceActionAvailable(bs, FP_GRIP)) && (bs->cur_ps.fd.forcePowersActive & (1 << FP_GRIP)) && InFieldOfVision(bs->viewangles, 50, a_fo))
		{ //already gripping someone, so hold it
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_GRIP;
			useTheForce = 1;
			forceHostile = 1;
		}
		else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_GRIP)) && BotForceActionAvailable(bs, FP_GRIP)) && bs->frame_Enemy_Len < MAX_GRIP_DISTANCE && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_GRIP]][FP_GRIP] && InFieldOfVision(bs->viewangles, 50, a_fo))
		{
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_GRIP;
			useTheForce = 1;
			forceHostile = 1;
		}	
		else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_RAGE)) && BotForceActionAvailable(bs, FP_RAGE) && !(bs->cur_ps.fd.forcePowersActive & (1 << FP_RAGE))) && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_RAGE]][FP_RAGE] )
		{
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_RAGE;
			useTheForce = 1;
			forceHostile = 0;
		}
		
		if (!useTheForce)
		{ //try neutral powers
			if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_PUSH)) && BotForceActionAvailable(bs, FP_PUSH)) && bs->cur_ps.fd.forceGripBeingGripped > level.time && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_PUSH]][FP_PUSH] && InFieldOfVision(bs->viewangles, 50, a_fo))
			{
				level.clients[bs->client].ps.fd.forcePowerSelected = FP_PUSH;
				useTheForce = 1;
				forceHostile = 1;
			}
			else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_SPEED)) && BotForceActionAvailable(bs, FP_SPEED) && !(bs->cur_ps.fd.forcePowersActive & (1 << FP_SPEED))) && g_entities[bs->client].health < 125 && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_SPEED]][FP_SPEED])
			{
				level.clients[bs->client].ps.fd.forcePowerSelected = FP_SPEED;
				useTheForce = 1;
				forceHostile = 0;
			}
			else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_SEE)) && BotForceActionAvailable(bs, FP_SEE) && !(bs->cur_ps.fd.forcePowersActive & (1 << FP_SEE))) && BotMindTricked(bs->client, bs->currentEnemy->s.number) && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_SEE]][FP_SEE])
			{
				level.clients[bs->client].ps.fd.forcePowerSelected = FP_SEE;
				useTheForce = 1;
				forceHostile = 0;
			}
			else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_PULL)) && BotForceActionAvailable(bs, FP_PULL)) && bs->frame_Enemy_Len < 250 && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_PULL]][FP_PULL] && InFieldOfVision(bs->viewangles, 50, a_fo))
			{
				level.clients[bs->client].ps.fd.forcePowerSelected = FP_PULL;
				useTheForce = 1;
				forceHostile = 1;
			}
		}
	}

	if (!useTheForce)
	{ //try powers that we don't care if we have an enemy for
		if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_HEAL)) && BotForceActionAvailable(bs, FP_HEAL)) && BotNeedsHealing(bs) && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_HEAL]][FP_HEAL] && bs->cur_ps.fd.forcePowerLevel[FP_HEAL] > FORCE_LEVEL_1)
		{
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_HEAL;
			useTheForce = 1;
			forceHostile = 0;
		}
		else if (((bs->cur_ps.fd.forcePowersKnown & (1 << FP_HEAL)) && BotForceActionAvailable(bs, FP_HEAL)) && BotNeedsHealing(bs) && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_HEAL]][FP_HEAL] && !bs->currentEnemy && bs->isCamping > level.time)
		{ //only meditate and heal if we're camping
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_HEAL;
			useTheForce = 1;
			forceHostile = 0;
		}
	}

	// ------------------------------------------------------------

	// ------------------------------------------------------------
	// Style Force "cover" pass:
	// If we didn't pick a Force power above, TAB/HYBRID get an extra chance
	// to use ANY Force power they already have (no loadout changes).
	// ------------------------------------------------------------
	if (!useTheForce && (bs->settings.botType == BOT_TAB || bs->settings.botType == BOT_HYBRID))
	{
		int now = level.time;
		int cd = (bs->settings.botType == BOT_TAB) ? 900 : 1500;
		if (botForceCoverUntil[bs->client] <= now)
		{
			int candidates[NUM_FORCE_POWERS];
			int candHostile[NUM_FORCE_POWERS];
			int candWeight[NUM_FORCE_POWERS];
			int num = 0;
			int totalW = 0;
			int p;
			qboolean hasEnemy = (bs->currentEnemy && bs->currentEnemy->client && bs->frame_Enemy_Vis) ? qtrue : qfalse;
			/* OBP R92: FP_TEAM_HEAL and FP_TEAM_FORCE previously performed two
			 * independent 64-client walks in the same candidate pass.  Build both
			 * support predicates lazily from one walk, only if either power reaches
			 * this switch. */
			qboolean teamSupportScanned = qfalse;
			qboolean nearbyHurtTeammate = qfalse;
			qboolean nearbyLowForceTeammate = qfalse;
			qboolean teamSupportNeedHeal = ((bs->cur_ps.fd.forcePowersKnown & (1 << FP_TEAM_HEAL)) && BotForceActionAvailable(bs, FP_TEAM_HEAL)) ? qtrue : qfalse;
			qboolean teamSupportNeedForce = ((bs->cur_ps.fd.forcePowersKnown & (1 << FP_TEAM_FORCE)) && BotForceActionAvailable(bs, FP_TEAM_FORCE)) ? qtrue : qfalse;

			for (p = 0; p < NUM_FORCE_POWERS; p++)
			{
				int need;
				int lvl;
				int w = 0;
				qboolean hostile = qfalse;

				if (!(bs->cur_ps.fd.forcePowersKnown & (1 << p)) || !BotForceActionAvailable(bs, p))
					continue;
				lvl = level.clients[bs->client].ps.fd.forcePowerLevel[p];
				if (lvl <= 0)
					continue;
				need = forcePowerNeeded[lvl][p];
				if (level.clients[bs->client].ps.fd.forcePower <= need)
					continue;

				// Avoid selecting already-active toggles.
				if (bs->cur_ps.fd.forcePowersActive & (1 << p))
					continue;

				switch (p)
				{
					case FP_HEAL:
						if (g_entities[bs->client].client &&
							g_entities[bs->client].client->ps.stats[STAT_HEALTH] < g_entities[bs->client].client->ps.stats[STAT_MAX_HEALTH])
						{
							w = 80;
						}
						break;
					case FP_SPEED:
						w = hasEnemy ? 60 : 30;
						break;
					case FP_SEE:
						w = hasEnemy ? 20 : 35;
						break;
					case FP_PROTECT:
						w = hasEnemy ? 55 : 15;
						break;
					case FP_ABSORB:
						w = hasEnemy ? 50 : 15;
						break;
					case FP_RAGE:
						w = hasEnemy ? 45 : 10;
						break;
					case FP_PUSH:
						hostile = qtrue;
						if (hasEnemy && bs->frame_Enemy_Len < 420.0f && InFieldOfVision(bs->viewangles, 65, a_fo))
							w = 70;
						break;
					case FP_PULL:
						hostile = qtrue;
						if (hasEnemy && bs->frame_Enemy_Len < 520.0f && InFieldOfVision(bs->viewangles, 65, a_fo))
							w = 55;
						break;
					case FP_GRIP:
						hostile = qtrue;
						if (hasEnemy && bs->frame_Enemy_Len < MAX_GRIP_DISTANCE && InFieldOfVision(bs->viewangles, 55, a_fo))
							w = 60;
						break;
					case FP_LIGHTNING:
						hostile = qtrue;
						if (hasEnemy && bs->frame_Enemy_Len < 520.0f && InFieldOfVision(bs->viewangles, 50, a_fo))
							w = 55;
						break;
					case FP_DRAIN:
						hostile = qtrue;
						if (hasEnemy && bs->frame_Enemy_Len < 360.0f && InFieldOfVision(bs->viewangles, 60, a_fo))
							w = 45;
						break;
					case FP_TELEPATHY:
						hostile = qtrue;
						if (hasEnemy && bs->frame_Enemy_Len < 700.0f && InFieldOfVision(bs->viewangles, 75, a_fo))
							w = 35;
						break;
					case FP_TEAM_HEAL:
					case FP_TEAM_FORCE:
						if (!teamSupportScanned)
						{
							int i;
							const float supportRadiusSq = 768.0f * 768.0f;

							teamSupportScanned = qtrue;
							for (i = 0; i < level.maxclients; i++)
							{
								gentity_t *mate = &g_entities[i];

								if (i == bs->client || !mate->inuse || !mate->client) continue;
								if (!OnSameTeam(&g_entities[bs->client], mate)) continue;
								if (mate->health <= 0) continue;
								if (DistanceSquared(mate->client->ps.origin, bs->origin) > supportRadiusSq) continue;

								if (mate->client->ps.stats[STAT_HEALTH] < mate->client->ps.stats[STAT_MAX_HEALTH])
									nearbyHurtTeammate = qtrue;
								if (mate->client->ps.fd.forcePower < 50)
									nearbyLowForceTeammate = qtrue;

								if ((!teamSupportNeedHeal || nearbyHurtTeammate) &&
									(!teamSupportNeedForce || nearbyLowForceTeammate))
									break;
							}
						}

						if (p == FP_TEAM_HEAL && nearbyHurtTeammate)
							w = 25;
						else if (p == FP_TEAM_FORCE && nearbyLowForceTeammate)
							w = 20;
						break;
					case FP_SABERTHROW:
						hostile = qtrue;
						if (bs->cur_ps.weapon == WP_SABER && hasEnemy && bs->frame_Enemy_Len > 220.0f && bs->frame_Enemy_Len < 900.0f && InFieldOfVision(bs->viewangles, 60, a_fo))
							w = 35;
						break;
					case FP_LEVITATION:
						// Jump/levitation is handled elsewhere; don't select it here.
						w = 0;
						break;
					default:
						// Unknown/unsupported: skip to avoid selecting no-op powers.
						w = 0;
						break;
				}

				if (w > 0)
				{
					candidates[num] = p;
					candHostile[num] = hostile ? 1 : 0;
					candWeight[num] = w;
					totalW += w;
					num++;
				}
			}

			if (num > 0 && totalW > 0)
			{
				int roll = Q_irand(1, totalW);
				int acc = 0;
				int pick = candidates[0];
				int pickHostile = candHostile[0];
				int i;

				for (i = 0; i < num; i++)
				{
					acc += candWeight[i];
					if (roll <= acc)
					{
						pick = candidates[i];
						pickHostile = candHostile[i];
						break;
					}
				}

				level.clients[bs->client].ps.fd.forcePowerSelected = pick;
				useTheForce = 1;
				forceHostile = pickHostile;
				botForceCoverUntil[bs->client] = now + cd;
			}
			else
			{
				botForceCoverUntil[bs->client] = now + 400;
			}
		}
	}

	// BOT type flavour (no weight edits):
	//  TAB    -> more willing to use offensive/utility Force.
	//  AOTC   -> largely avoids offensive Force (plays more like a gunner).
	//  HYBRID -> sometimes uses offensive Force, but less often than TAB.
	// ------------------------------------------------------------
	if (useTheForce)
	{
		int sel = level.clients[bs->client].ps.fd.forcePowerSelected;
		if ((bs && bs->settings.botType == BOT_AOTC) && BotForceIsOffensive(sel))
		{
			// Gunners keep it simple: mostly defensive/utility Force only.
			useTheForce = 0;
			forceHostile = 0;
		}
		else if ((bs && bs->settings.botType == BOT_HYBRID) && BotForceIsOffensive(sel))
		{
			// Hybrids: still use offensive Force, but not constantly.
			if (Q_irand(0, 100) < 55)
			{
				useTheForce = 0;
				forceHostile = 0;
			}
		}
	}

	if (useTheForce && forceHostile)
	{
		if (bs->currentEnemy && bs->currentEnemy->client &&
			!ForcePowerUsableOn(&g_entities[bs->client], bs->currentEnemy, level.clients[bs->client].ps.fd.forcePowerSelected))
		{
			useTheForce = 0;
			forceHostile = 0;
		}
	}

	doingFallback = 0;

	bs->deathActivitiesDone = 0;

	{
		int usedItem = 0;
		int useChance = 50; // default behaviour (approx old 50%)
		int now = level.time;

		usedItem = BotUseInventoryItem(bs);

		// AOTC/HYBRID: additional "item cover" pass that can pick from ANY owned holdable.
		// (Does not grant items; only chooses among STAT_HOLDABLE_ITEMS.)
		if (!usedItem && (bs->settings.botType == BOT_AOTC || bs->settings.botType == BOT_HYBRID))
		{
			if (botItemCoverUntil[bs->client] <= now)
			{
				if (BotStyle_SelectAnyHoldable(bs))
				{
					usedItem = 1;
					botItemCoverUntil[bs->client] = now + ((bs->settings.botType == BOT_AOTC) ? 900 : 1400);
				}
				else
				{
					botItemCoverUntil[bs->client] = now + 600;
				}
			}
		}

		// Item use frequency by bot style (no loadout/skill changes).
		if (bs->settings.botType == BOT_AOTC) { useChance = 80; }
		else if (bs->settings.botType == BOT_HYBRID) { useChance = 60; }
		else if (bs->settings.botType == BOT_TAB) { useChance = 35; }

		if (usedItem)
		{
			if ((rand() % 100) < useChance)
			{
				trap_EA_Use(bs->client);
			}
		}
	}

	if (bs->cur_ps.ammo[weaponData[bs->cur_ps.weapon].ammoIndex] < weaponData[bs->cur_ps.weapon].energyPerShot)
	{
		if (BotTryAnotherWeapon(bs))
		{
			return;
		}
	}
	else
	{
		//RACC - You see your enemy, quit trying to plant mines
		if (bs->currentEnemy && bs->lastVisibleEnemyIndex == bs->currentEnemy->s.number &&
			bs->frame_Enemy_Vis && bs->forceWeaponSelect /*&& bs->plantContinue < level.time*/)
		{
			bs->forceWeaponSelect = 0;
		}


		if (bs->plantContinue > level.time)
		{
			bs->doAttack = 1;
			bs->destinationGrabTime = 0;
		}

		//RACC - you need to switch to the det pack to be able do your det detpacks command
		if (!bs->forceWeaponSelect && bs->cur_ps.hasDetPackPlanted && bs->plantKillEmAll > level.time)
		{
			bs->forceWeaponSelect = WP_DET_PACK;
		}

		if (bs->forceWeaponSelect)
		{
			selResult = BotSelectChoiceWeapon(bs, bs->forceWeaponSelect, 1);
		}

		if (selResult)
		{
			if (selResult == 2)
			{ //newly selected
				return;
			}
		}
		else if (BotSelectIdealWeapon(bs))
		{
			return;
		}
	}
	/*if (BotSelectMelee(bs))
	{
		return;
	}*/

	//RACC - Update reaction speed
	reaction = bs->skills.reflex/bs->settings.skill;


	// Bot style: tweak raw reaction for non-default types (TAB fastest, AOTC mid).
	// Keep BOT_DEFAULT identical to stock behaviour.
	if (bs->settings.botType == BOT_TAB)
	{
		reaction *= 0.65f;
	}
	else if (bs->settings.botType == BOT_HYBRID)
	{
		reaction *= 0.75f;
	}
	else if (bs->settings.botType == BOT_AOTC)
	{
		reaction *= 0.85f;
	}

	// Small per-bot variance: personality scalar <1 means slightly slower reactions, >1 slightly faster.
	// (BOT_DEFAULT always returns 1.0)
	reaction *= (1.0f / stylePersonality);


	if (reaction < 0)
	{
		reaction = 0;
	}
	if (reaction > 2000)
	{
		reaction = 2000;
	}

	if (!bs->currentEnemy)
	{
		bs->timeToReact = level.time + reaction;
	}

	//RACC - Blow detpacks
	if (bs->cur_ps.weapon == WP_DET_PACK && bs->cur_ps.hasDetPackPlanted && bs->plantKillEmAll > level.time)
	{
		bs->doAltAttack = 1;
	}

	if (bs->wpCamping)
	{
		if (bs->isCamping < level.time)
		{
			bs->wpCamping = NULL;
			bs->isCamping = 0;
		}

		if (bs->currentEnemy && bs->frame_Enemy_Vis)
		{
			bs->wpCamping = NULL;
			bs->isCamping = 0;
		}
	}

	BotDetourFromStalledRoute(bs);
	BotMonitorGroundEntry(bs);
	if (bs->wpCurrent &&
		(bs->wpSeenTime < level.time || bs->wpTravelTime < level.time))
	{
		botLiftDetour_t *route = &botLiftDetours[bs->client];
		if (BotLiftRouteActive(bs) && route->trafficDetour && route->localContinuation && !bs->wpDestination)
			bs->wpDirection = route->localDirection;
		bs->wpCurrent = NULL;
		route->routeCount = 0;
	}

	if (bs->currentEnemy)
	{
		if (bs->enemySeenTime < level.time ||
			!PassStandardEnemyChecks(bs, bs->currentEnemy))
		{
			if (bs->revengeEnemy == bs->currentEnemy &&
				bs->currentEnemy->health < 1 &&
				bs->lastAttacked && bs->lastAttacked == bs->currentEnemy)
			{
				//CHAT: Destroyed hated one [KilledHatedOne section]
				bs->chatObject = bs->revengeEnemy;
				bs->chatAltObject = NULL;
				BotDoChat(bs, "KilledHatedOne", 1);
				bs->revengeEnemy = NULL;
				bs->revengeHateLevel = 0;
			}
			else if (bs->currentEnemy->health < 1 && PassLovedOneCheck(bs, bs->currentEnemy) &&
				bs->lastAttacked && bs->lastAttacked == bs->currentEnemy)
			{
				//CHAT: Killed
				bs->chatObject = bs->currentEnemy;
				bs->chatAltObject = NULL;
				BotDoChat(bs, "Killed", 0);
			}

			bs->currentEnemy = NULL;
		}
	}

	if (BotMayAcceptPrivateDuel(bs, bs->currentEnemy))
	{
		if (bs->currentEnemy && bs->currentEnemy->client &&
			bs->cur_ps.weapon == WP_SABER &&
			g_privateDuel.integer &&
			bs->frame_Enemy_Vis &&
			bs->frame_Enemy_Len < 400 &&
			bs->currentEnemy->client->ps.weapon == WP_SABER &&
			//[BotTweaks]
			//sabers should have to be fully holstered to have this work.
			bs->currentEnemy->client->ps.saberHolstered == 2)
			//bs->currentEnemy->client->ps.saberHolstered)
			//[/BotTweaks]
		{
			vec3_t e_ang_vec;

			VectorSubtract(bs->currentEnemy->client->ps.origin, bs->eye, e_ang_vec);

			if (InFieldOfVision(bs->viewangles, 100, e_ang_vec))
			{ //Our enemy has his saber holstered and has challenged us to a duel, so challenge him back
				if (!bs->cur_ps.saberHolstered)
				{
					Cmd_ToggleSaber_f(&g_entities[bs->client]);
				}
				else
				{
					if (bs->currentEnemy->client->ps.duelIndex == bs->client &&
						bs->currentEnemy->client->ps.duelTime > level.time &&
						!bs->cur_ps.duelInProgress)
					{
						Cmd_EngageDuel_f(&g_entities[bs->client]);
					}
				}

				bs->doAttack = 0;
				bs->doAltAttack = 0;
				//[SaberSys]
				bs->doSaberThrow = 0;
				//[/SaberSys]
				bs->botChallengingTime = level.time + 100;
				bs->beStill = level.time + 100;
			}
		}
	}
	//Apparently this "allows you to cheese" when fighting against bots. I'm not sure why you'd want to con bots
	//into an easy kill, since they're bots and all. But whatever.

	//RACC - off the bot paths, try to find the nearest path point.
	if (!bs->wpCurrent)
	{
		const botLiftDetour_t *lift = &botLiftDetours[bs->client];
		wp = BotNearestVisibleWPExcept(bs->origin, bs->client,
			lift->avoidUntil > level.time ? lift->avoidMask : NULL);
		wp = BotRepairGroundEntry(bs, wp,
			lift->avoidUntil > level.time ? lift->avoidMask : NULL);

		if (wp != -1)
		{
			bs->wpCurrent = gWPArray[wp];
			BotCommitToWaypoint(bs, wp);
			bs->wpSeenTime = level.time + 1500;
			bs->wpTravelTime = level.time + 10000; //never take more than 10 seconds to travel to a waypoint
		}
	}

	if ((bs->enemySeenTime < level.time || !bs->frame_Enemy_Vis || !bs->currentEnemy)
		&& (bs->client < 0 || bs->client >= MAX_CLIENTS || level.time >= botNextEnemyScanTime[bs->client]))
	{
		enemy = ScanForEnemies(bs);

		if (enemy != -1)
		{
			bs->currentEnemy = &g_entities[enemy];
			bs->enemySeenTime = level.time + ENEMY_FORGET_MS;
			if (bs->client >= 0 && bs->client < MAX_CLIENTS)
			{
				botNextEnemyScanTime[bs->client] = level.time + 50;
			}
		}
		else if (bs->client >= 0 && bs->client < MAX_CLIENTS)
		{
			// A bot without a visible target used to rescan every 50 ms AI tick.
			// Stagger failed scans over 150-250 ms: target acquisition remains
			// responsive while 50-64 idle bots no longer perform synchronized full
			// client/NPC visibility scans twenty times per second.
			botNextEnemyScanTime[bs->client] = level.time + 150 + ((bs->client * 37) % 101);
		}
	}

	if (!bs->squadLeader && !bs->isSquadLeader)
	{
		BotScanForLeader(bs);
	}

	if (!bs->squadLeader && bs->squadCannotLead < level.time)
	{ //if still no leader after scanning, then become a squad leader
		bs->isSquadLeader = 1;
	}

	if (bs->isSquadLeader && bs->squadLeader)
	{ //we don't follow anyone if we are a leader
		bs->squadLeader = NULL;
	}

	wpobject_t *measuredWaypoint = bs->wpCurrent;
	//ESTABLISH VISIBILITIES AND DISTANCES FOR THE WHOLE FRAME HERE
	if (bs->wpCurrent)
	{
		if (g_RMG.integer)
		{ //this is somewhat hacky, but in RMG we don't really care about vertical placement because points are scattered across only the terrain.
			vec3_t vecB, vecC;

			vecB[0] = bs->origin[0];
			vecB[1] = bs->origin[1];
			vecB[2] = bs->origin[2];

			vecC[0] = bs->wpCurrent->origin[0];
			vecC[1] = bs->wpCurrent->origin[1];
			vecC[2] = vecB[2];


			VectorSubtract(vecC, vecB, a);
		}
		else
		{
			VectorSubtract(bs->wpCurrent->origin, bs->origin, a);
		}
		bs->frame_Waypoint_Len = VectorLength(a);

		visResult = WPOrgVisible(&g_entities[bs->client], bs->origin, bs->wpCurrent->origin, bs->client);

		//RACC - There's a force field between you and your target WP.  turn around and go the other direction.
		if (visResult == 2)
		{
			bs->frame_Waypoint_Vis = 0;
			bs->wpSeenTime = 0;

			// try to route around this one point, but keep overall destination
			if (!TrySwitchWPBranch(bs)) {
				bs->wpDestination = NULL; // only if we *truly* can’t route
			}
		}

		else if (visResult)
		{
			bs->frame_Waypoint_Vis = 1;
		}
		else
		{
			bs->frame_Waypoint_Vis = 0;
		}
	}

	if (bs->currentEnemy)
	{
		if (bs->currentEnemy->client)
		{
			VectorCopy(bs->currentEnemy->client->ps.origin, eorg);
			eorg[2] += bs->currentEnemy->client->ps.viewheight;
		}
		else
		{
			VectorCopy(bs->currentEnemy->s.origin, eorg);
		}

		VectorSubtract(eorg, bs->eye, a);
		bs->frame_Enemy_Len = VectorLength(a);

		if (OrgVisible(bs->eye, eorg, bs->client))
		{
			bs->frame_Enemy_Vis = 1;
			VectorCopy(eorg, bs->lastEnemySpotted);
			VectorCopy(bs->origin, bs->hereWhenSpotted);
			bs->lastVisibleEnemyIndex = bs->currentEnemy->s.number;
			//VectorCopy(bs->eye, bs->lastEnemySpotted);
			bs->hitSpotted = 0;
		}
		else
		{
			bs->frame_Enemy_Vis = 0;
		}
	}
	else
	{
		bs->lastVisibleEnemyIndex = ENTITYNUM_NONE;
		if (bs->client >= 0 && bs->client < MAX_CLIENTS)
			botR68CombatEnemyPlusOne[bs->client] = 0;
	}
	//END

	if (bs->frame_Enemy_Vis)
	{
		bs->enemySeenTime = level.time + ENEMY_FORGET_MS;
	}

	if (bs->wpCurrent)
	{
		int wpTouchDist = BOT_WPTOUCH_DISTANCE;
		qboolean waitForLift = qfalse;
		WPConstantRoutine(bs);

		if (!bs->wpCurrent)
		{ //WPConstantRoutine has the ability to nullify the waypoint if it fails certain checks, so..
			return;
		}

		// Real vertical movers can have unflagged boarding waypoints.
		if (bs->wpCurrent)
		{
			waitForLift = BotWaitForPlatform(bs);
			if (waitForLift) {
				bs->wpTravelTime = level.time + 10000;
				bs->wpSeenTime = level.time + 1500;
				trap_EA_Use(bs->client);
			}
		}
		if ((bs->wpCurrent->flags & WPFLAG_NOMOVEFUNC) &&
            !BotJetpackOwnsMovement(bs) && !BotForceTraversalActive(bs) &&
            !BotGrappleTraversalActive(bs) && !(client->ps.pm_flags & PMF_STUCK_TO_WALL))
		{
			if (CheckForFunc(bs->wpCurrent->origin, -1) &&
				BotLiftMoverAtWaypoint(bs->wpCurrent) == ENTITYNUM_NONE)
			{
				bs->beStill = level.time + 500; //func brush under.. wait
			}
		}

		if (bs->frame_Waypoint_Vis || (bs->wpCurrent->flags & WPFLAG_NOVIS))
		{
			if (g_RMG.integer)
			{
				bs->wpSeenTime = level.time + 5000; //if we lose sight of the point, we have 1.5 seconds to regain it before we drop it
			}
			else
			{
				bs->wpSeenTime = level.time + 1500; //if we lose sight of the point, we have 1.5 seconds to regain it before we drop it
			}
		}
		VectorCopy(bs->wpCurrent->origin, bs->goalPosition);
		if (bs->wpDirection)
		{
			goalWPIndex = bs->wpCurrent->index-1;
		}
		else
		{
			goalWPIndex = bs->wpCurrent->index+1;
		}

		
		//RACC - Set goalAngles
		if (bs->wpCamping)
		{//RACC - pitch the camping tent.
			VectorSubtract(bs->wpCampingTo->origin, bs->origin, a);
			vectoangles(a, ang);
			VectorCopy(ang, bs->goalAngles);

			VectorSubtract(bs->origin, bs->wpCamping->origin, a);
			if (VectorLength(a) < 64)
			{
				VectorCopy(bs->wpCamping->origin, bs->goalPosition);
				bs->beStill = level.time + 1000;

				if (!bs->campStanding)
				{
					bs->duckTime = level.time + 1000;
				}
			}
		}
		else if (goalWPIndex >= 0 && goalWPIndex < gWPNum && gWPArray[goalWPIndex] && gWPArray[goalWPIndex]->inuse &&
			!(gLevelFlags & LEVELFLAG_NOPOINTPREDICTION))
		{
			VectorSubtract(gWPArray[goalWPIndex]->origin, bs->origin, a);
			vectoangles(a, ang);
			VectorCopy(ang, bs->goalAngles);
		}
		else
		{
			VectorSubtract(bs->wpCurrent->origin, bs->origin, a);
			vectoangles(a, ang);
			VectorCopy(ang, bs->goalAngles);
		}

		if ((!BotLiftRouteActive(bs) || botLiftDetours[bs->client].localContinuation) &&
			(bs->destinationGrabTime < level.time ||
			((g_gametype.integer == GT_CTF || g_gametype.integer == GT_CTY) && CarryingCapObjective(bs))))
		{
			GetIdealDestination(bs);
		}
		
		//RACC - Can't get to destination from here
		if (bs->wpCurrent && bs->wpDestination && !BotLiftRouteActive(bs))
		{
			if (TotalTrailDistance(bs->wpCurrent->index,
				bs->wpDestination->index,
				bs) == -1 && !bs->wpCurrent->neighbornum)
			{
				int idleWP = GetBestIdleGoal(bs);
				if (idleWP != -1 && gWPArray[idleWP] && gWPArray[idleWP]->inuse)
				{
					bs->wpDestination = gWPArray[idleWP];
				}
				else
				{
					bs->wpDestination = NULL;
					bs->destinationGrabTime = level.time + 3000; // shorter penalty
				}
			}

		}

		if (g_RMG.integer)
		{
			if (bs->frame_Waypoint_Vis)
			{
				if (bs->wpCurrent && !bs->wpCurrent->flags)
				{
					wpTouchDist *= 3;
				}
			}
		}

		//RACC - Touched a waypoint.  Do touch stuff and move onto next waypoint.
		if (!waitForLift && bs->wpCurrent == measuredWaypoint && (bs->frame_Waypoint_Len < wpTouchDist || (g_RMG.integer && bs->frame_Waypoint_Len < wpTouchDist*2) || BotPassedOrdinaryWaypoint(bs) || BotLiftWaypointReached(bs)))
		{
			wpobject_t *touched = bs->wpCurrent;
			WPTouchRoutine(bs);
			if (!BotAdvanceLiftDetour(bs, touched) && bs->wpCurrent == touched) {
				desiredIndex = touched->index + (bs->wpDirection ? -1 : 1);
				if (PassWayCheck(bs, desiredIndex)) {
					bs->wpCurrent = gWPArray[desiredIndex];
				} else if (!BotReverseOrdinaryTrail(bs, touched)) {
					if (bs->wpDestination) {
						bs->wpDestination = NULL;
						bs->destinationGrabTime = level.time + 10000;
					}
					bs->wpDirection ^= 1;
				}
			}
			if (bs->wpCurrent != touched && !bs->wpCamping)
				VectorCopy(bs->wpCurrent->origin, bs->goalPosition);
		}
	}
	else //We can't find a waypoint, going to need a fallback routine.
	{
		doingFallback = BotFallbackNavigation(bs);
	}

	if (g_RMG.integer)
	{ //for RMG if the bot sticks around an area too long, jump around randomly some to spread to a new area (horrible hacky method)
		vec3_t vSubDif;

		VectorSubtract(bs->origin, bs->lastSignificantAreaChange, vSubDif);
		if (VectorLength(vSubDif) > 1500)
		{
			VectorCopy(bs->origin, bs->lastSignificantAreaChange);
			bs->lastSignificantChangeTime = level.time + 20000;
		}

		if (bs->lastSignificantChangeTime < level.time)
		{
			bs->iHaveNoIdeaWhereIAmGoing = level.time + 17000;
		}
	}

	if (bs->iHaveNoIdeaWhereIAmGoing > level.time && !bs->currentEnemy)
	{
		VectorCopy(preFrameGAngles, bs->goalAngles);
		bs->wpCurrent = NULL;
		bs->wpSwitchTime = level.time + 150;
		doingFallback = BotFallbackNavigation(bs);
		bs->jumpTime = level.time + 150;
		bs->jumpHoldTime = level.time + 150;
		bs->jDelay = 0;
		bs->lastSignificantChangeTime = level.time + 25000;
	}

	if (bs->wpCurrent && g_RMG.integer)
	{
		qboolean doJ = qfalse;

		if (bs->wpCurrent->origin[2]-192 > bs->origin[2])
		{
			doJ = qtrue;
		}
		else if ((bs->wpTravelTime - level.time) < 5000 && bs->wpCurrent->origin[2]-64 > bs->origin[2])
		{
			doJ = qtrue;
		}
		else if ((bs->wpTravelTime - level.time) < 7000 && (bs->wpCurrent->flags & WPFLAG_RED_FLAG))
		{
			if ((level.time - bs->jumpTime) > 200)
			{
				bs->jumpTime = level.time + 100;
				bs->jumpHoldTime = level.time + 100;
				bs->jDelay = 0;
			}
		}
		else if ((bs->wpTravelTime - level.time) < 7000 && (bs->wpCurrent->flags & WPFLAG_BLUE_FLAG))
		{
			if ((level.time - bs->jumpTime) > 200)
			{
				bs->jumpTime = level.time + 100;
				bs->jumpHoldTime = level.time + 100;
				bs->jDelay = 0;
			}
		}
		else if (bs->wpCurrent->index > 0)
		{
			if ((bs->wpTravelTime - level.time) < 7000)
			{
				if ((gWPArray[bs->wpCurrent->index-1]->flags & WPFLAG_RED_FLAG) ||
					(gWPArray[bs->wpCurrent->index-1]->flags & WPFLAG_BLUE_FLAG))
				{
					if ((level.time - bs->jumpTime) > 200)
					{
						bs->jumpTime = level.time + 100;
						bs->jumpHoldTime = level.time + 100;
						bs->jDelay = 0;
					}
				}
			}
		}

		if (doJ)
		{
			bs->jumpTime = level.time + 1500;
			bs->jumpHoldTime = level.time + 1500;
			bs->jDelay = 0;
		}
	}

	if (doingFallback)
	{
		bs->doingFallback = qtrue;
	}
	else
	{
		bs->doingFallback = qfalse;
	}

	if (bs->timeToReact < level.time && bs->currentEnemy && bs->enemySeenTime > level.time + (ENEMY_FORGET_MS - (ENEMY_FORGET_MS*0.2)))
	{
		if (bs->frame_Enemy_Vis)
		{
			cBAI = CombatBotAI(bs, thinktime);
		}
		else if (bs->cur_ps.weaponstate == WEAPON_CHARGING_ALT)
		{ //keep charging in case we see him again before we lose track of him
			bs->doAltAttack = 1;
		}
		else if (bs->cur_ps.weaponstate == WEAPON_CHARGING)
		{ //keep charging in case we see him again before we lose track of him
			bs->doAttack = 1;
		}

		// OBP R68: the old 100 ms combat destination refresh caused high-level
		// route reconsideration up to ten times per second.  Refresh promptly once
		// when the target changes, then keep the same strategic destination for a
		// short 600 ms window.  Local R65-R68 combat movement remains frame-reactive.
		{
			const int enemyPlusOne = bs->currentEnemy->s.number + 1;
			if (botR68CombatEnemyPlusOne[bs->client] != enemyPlusOne)
			{
				botR68CombatEnemyPlusOne[bs->client] = enemyPlusOne;
				if (bs->destinationGrabTime > level.time + 100)
					bs->destinationGrabTime = level.time + 100;
			}
			else if (bs->destinationGrabTime > level.time + BOT_R68_COMBAT_DEST_REFRESH_MS)
			{
				bs->destinationGrabTime = level.time + BOT_R68_COMBAT_DEST_REFRESH_MS;
			}
		}

		//RACC - set headlevel of the baddie
		if (bs->currentEnemy->client)
		{
			VectorCopy(bs->currentEnemy->client->ps.origin, headlevel);
			headlevel[2] += bs->currentEnemy->client->ps.viewheight;
		}
		else
		{
			VectorCopy(bs->currentEnemy->client->ps.origin, headlevel);
		}


		//RACC - try shooting a flechette alt bolt at an enemy you just lost track of.
		if (!bs->frame_Enemy_Vis)
		{
			//if (!bs->hitSpotted && VectorLength(a) > 256)
			if (OrgVisible(bs->eye, bs->lastEnemySpotted, -1))
			{
				vec3_t pursuitGoal, pursuitDelta;

				VectorCopy(bs->lastEnemySpotted, headlevel);
				VectorSubtract(headlevel, bs->eye, a);
				vectoangles(a, ang);
				VectorCopy(ang, bs->goalAngles);

				/*
				 * OBP R65: use the LOS result we already paid for above to pursue the
				 * enemy's last-known position for this short post-visibility window.
				 * Keep it horizontal and local; normal waypoint routing takes over for
				 * larger height changes or once the last spot is reached.  This adds no
				 * new scan, PVS check or visibility trace.
				 */
				VectorCopy(bs->lastEnemySpotted, pursuitGoal);
				pursuitGoal[2] = bs->origin[2];
				VectorSubtract(pursuitGoal, bs->origin, pursuitDelta);
				if (fabs(bs->lastEnemySpotted[2] - bs->eye[2]) < 96.0f &&
					VectorLengthSquared(pursuitDelta) > (160.0f * 160.0f) &&
					VectorLengthSquared(pursuitDelta) < (900.0f * 900.0f))
				{
					VectorCopy(pursuitGoal, bs->goalPosition);
				}

				if (bs->cur_ps.weapon == WP_FLECHETTE &&
					bs->cur_ps.weaponstate == WEAPON_READY &&
					bs->currentEnemy && bs->currentEnemy->client)
				{
					mLen = VectorLength(a) > 128;
					if (mLen > 128 && mLen < 1024)
					{
						VectorSubtract(bs->currentEnemy->client->ps.origin, bs->lastEnemySpotted, a);

						if (VectorLength(a) < 300)
						{
							bs->doAltAttack = 1;
						}
					}
				}
			}
		}
		else
		{
			bLeadAmount = BotWeaponCanLead(bs);
			// BOT type flavour: gunners lead a bit more; jedis rely less on leading.
			if (bLeadAmount)
			{
				if ((bs && bs->settings.botType == BOT_AOTC))
				{
					bLeadAmount *= 1.15f;
				}
				else if ((bs && bs->settings.botType == BOT_TAB))
				{
					bLeadAmount *= 0.90f;
				}
				else if ((bs && bs->settings.botType == BOT_HYBRID))
				{
					bLeadAmount *= 1.05f;
				}
			}
				if ((bs->skills.accuracy/bs->settings.skill) <= 8 && bLeadAmount)
			{
				BotAimLeading(bs, headlevel, bLeadAmount);
			}
			else
			{
				VectorSubtract(headlevel, bs->eye, a);
				vectoangles(a, ang);
				VectorCopy(ang, bs->goalAngles);
			}

			BotAimOffsetGoalAngles(bs);
		}
	}

	// After combat decisions, adjust positioning according to bot type.
	// This only nudges movement/spacing; it never changes loadouts/weights.
	BotStyle_ChooseCover(bs, stylePersonality);

	if (bs->cur_ps.saberInFlight)
	{
		bs->saberThrowTime = level.time + Q_irand(4000, 10000);
	}

	if (bs->currentEnemy)
	{
		//RACC - handle saber combat (other than the attack button pressing).
		if (BotGetWeaponRange(bs) == BWEAPONRANGE_SABER)
		{
			int saberRange = SABER_ATTACK_RANGE;
			// BOT type flavour (doesn't touch any weights):
			// TAB closes for saber more aggressively; AOTC a bit less.
			if ((bs && bs->settings.botType == BOT_TAB))
			{
				saberRange = (int)(saberRange * 1.35f);
			}
			else if ((bs && bs->settings.botType == BOT_AOTC))
			{
				saberRange = (int)(saberRange * 0.80f);
			}

			VectorSubtract(bs->currentEnemy->client->ps.origin, bs->eye, a_fo);
			vectoangles(a_fo, a_fo);

			if (bs->saberPowerTime < level.time)
			{ //Don't just use strong attacks constantly, switch around a bit
				if (Q_irand(1, 10) <= 5)
				{
					bs->saberPower = qtrue;
				}
				else
				{
					bs->saberPower = qfalse;
				}

				bs->saberPowerTime = level.time + Q_irand(3000, 15000);
			}

			//RACC - switch stance if you want to.
	/*

			if (  !g_entities[bs->client].client->saber[1].model[0] && !g_entities[bs->client].client->saber[0].numBlades > 1 && !WP_SaberCanTurnOffSomeBlades(&g_entities[bs->client].client->saber[0] ) )
			{
				//RACC - switch to heavy if you're attacking a health opponent,
				//using a single saber, and have the red stance available.
				if (bs->currentEnemy->health > 250 
					&& g_entities[bs->client].client->ps.fd.forcePowerLevel[FP_SABER_OFFENSE] > 2)
				{		

					if (g_entities[bs->client].client->ps.fd.saberAnimLevel != SS_STRONG 
						&& bs->saberPower)
					{ //if we are up against someone with a lot of health and we have a strong attack available, then h4q them
						Cmd_SaberAttackCycle_f(&g_entities[bs->client]);
					}
				}
				else if (bs->currentEnemy->health > 100 
					&& g_entities[bs->client].client->ps.fd.forcePowerLevel[FP_SABER_OFFENSE] > 1)
				{
					if (g_entities[bs->client].client->ps.fd.saberAnimLevel != SS_MEDIUM)
					{ //they're down on health a little, use level 2 if we can
						Cmd_SaberAttackCycle_f(&g_entities[bs->client]);
					}
				}
				else
				{
					if (g_entities[bs->client].client->ps.fd.saberAnimLevel != SS_FAST)
					{ //they've gone below 40 health, go at them with quick attacks
						Cmd_SaberAttackCycle_f(&g_entities[bs->client]);
					}
				}
			}

			if (g_gametype.integer == GT_COOPERATIVE)
			{
				saberRange *= 3;
			}
*/
			if (bs->frame_Enemy_Len <= saberRange)
			{
				SaberCombatHandling(bs);

				{
					int meleeStrafeDist = 80;
					if ((bs && bs->settings.botType == BOT_TAB))
					{
						meleeStrafeDist = 140;
					}
					else if ((bs && bs->settings.botType == BOT_HYBRID))
					{
						meleeStrafeDist = 110;
					}
					else if ((bs && bs->settings.botType == BOT_AOTC))
					{
						meleeStrafeDist = 60;
					}

					if (bs->frame_Enemy_Len < meleeStrafeDist)
					{
						meleestrafe = 1;
					}
				}
			}
			//RACC - Try throwing the saber
			else if (bs->saberThrowTime < level.time && !bs->cur_ps.saberInFlight &&
				(bs->cur_ps.fd.forcePowersKnown & (1 << FP_SABERTHROW)))
			{
				int saberThrowFOV = 30;
				float saberThrowMaxRange = BOT_SABER_THROW_RANGE;
				if ((bs && bs->settings.botType == BOT_TAB))
				{
					saberThrowFOV = 55;
					saberThrowMaxRange = BOT_SABER_THROW_RANGE * 1.10f;
				}
				else if ((bs && bs->settings.botType == BOT_AOTC))
				{
					saberThrowFOV = 20;
					saberThrowMaxRange = BOT_SABER_THROW_RANGE * 0.85f;
				}

				if (!InFieldOfVision(bs->viewangles, saberThrowFOV, a_fo) ||
					bs->frame_Enemy_Len >= saberThrowMaxRange)
				{
					// conditions not met - skip
				}
				else
				{
				//[SaberSys]
				bs->doSaberThrow = 1;
				bs->doAltAttack = 0;
				//bs->doAltAttack = 1;
				//[/SaberSys]
				bs->doAttack = 0;
				}
			}
			//RACC - Maintain saber throw
			else if (bs->cur_ps.saberInFlight && bs->frame_Enemy_Len > 300 && bs->frame_Enemy_Len < BOT_SABER_THROW_RANGE)
			{
				//[SaberSys]
				bs->doSaberThrow = 1;
				bs->doAltAttack = 0;
				//bs->doAltAttack = 1;
				//[/SaberSys]
				bs->doAttack = 0;
			}
		}
		else if (BotGetWeaponRange(bs) == BWEAPONRANGE_MELEE)
		{
			if (bs->frame_Enemy_Len <= MELEE_ATTACK_RANGE)
			{
				MeleeCombatHandling(bs);
				meleestrafe = 1;
			}
		}
	}

	if (doingFallback == 2 && bs->currentEnemy)
	{
		VectorCopy(bs->origin, bs->goalPosition);
	}

	//RACC - Force jumping to waypoint, you're pretty close to target so quit Force Jumping
	if (bs->forceJumping > level.time)
	{
		VectorCopy(bs->origin, noz_x);
		VectorCopy(bs->goalPosition, noz_y);

		noz_x[2] = noz_y[2];

		VectorSubtract(noz_x, noz_y, noz_x);

		if (VectorLength(noz_x) < 32)
		{
			fjHalt = 1;
		}
	}

	//RACC - Chat action code.

	// Wait to chat when safe, but keep a carried objective moving home. The
	// queued chat is still sent at its normal time while the carrier travels.
	if (bs->doChat && bs->chatTime > level.time &&
		(!bs->currentEnemy || !bs->frame_Enemy_Vis) && !CarryingCapObjective(bs))
	{
		return;
	}
	//RACC - Attempting to chat but also see an enemy.  Time to abort chatting
	else if (bs->doChat && bs->currentEnemy && bs->frame_Enemy_Vis)
	{
		//bs->chatTime = level.time + bs->chatTime_stored;
		bs->doChat = 0; //do we want to keep the bot waiting to chat until after the enemy is gone?
		bs->chatTeam = 0;
	}
	//RACC - Otherwise, do the chat.
	else if (bs->doChat && bs->chatTime <= level.time)
	{
		if (bs->chatTeam)
		{
			trap_EA_SayTeam(bs->client, bs->currentChat);
			bs->chatTeam = 0;
		}
		else
		{
			trap_EA_Say(bs->client, bs->currentChat);
		}
		if (bs->doChat == 2)
		{
			BotReplyGreetings(bs);
		}
		bs->doChat = 0;
	}

	//RACC - Check for loose flags and such.
	CTFFlagMovement(bs);
	BotObjectivePickupMovement(bs);

	//RACC - Attacking mission objective code.
	if (/*bs->wpDestination &&*/ bs->shootGoal &&
		/*bs->wpDestination->associated_entity == bs->shootGoal->s.number &&*/
		bs->shootGoal->health > 0 && bs->shootGoal->takedamage)
	{
		dif[0] = (bs->shootGoal->r.absmax[0]+bs->shootGoal->r.absmin[0])/2;
		dif[1] = (bs->shootGoal->r.absmax[1]+bs->shootGoal->r.absmin[1])/2;
		dif[2] = (bs->shootGoal->r.absmax[2]+bs->shootGoal->r.absmin[2])/2;

		if (!bs->currentEnemy || bs->frame_Enemy_Len > 256)
		{ //if someone is close then don't stop shooting them for this
			VectorSubtract(dif, bs->eye, a);
			vectoangles(a, a);
			VectorCopy(a, bs->goalAngles);

			if (InFieldOfVision(bs->viewangles, 30, a) &&
				EntityVisibleBox(bs->origin, NULL, NULL, dif, bs->client, bs->shootGoal->s.number))
			{
				bs->doAttack = 1;
			}
		}
	}

	//RACC -  explosives code!
	if (bs->cur_ps.hasDetPackPlanted)
	{ //check if our enemy gets near it and detonate if he does
		BotCheckDetPacks(bs);
	}
	//RACC - Ok, we can't see our enemy at the moment, and we didn't just plant a mine/detpack, so try to plant some mines/bombs to get them.
	else if (bs->currentEnemy && bs->lastVisibleEnemyIndex == bs->currentEnemy->s.number && !bs->frame_Enemy_Vis && bs->plantTime < level.time &&
		//[SaberSys]
		!bs->doAttack && !bs->doAltAttack && !bs->doSaberThrow)
		//!bs->doAttack && !bs->doAltAttack)
		//[/SaberSys]
	{
		VectorSubtract(bs->origin, bs->hereWhenSpotted, a);

		if (bs->plantDecided > level.time || (bs->frame_Enemy_Len < BOT_PLANT_DISTANCE*2 && VectorLength(a) < BOT_PLANT_DISTANCE))
		{
			//RACC - check to see if we can switch to mines or det packs.
			mineSelect = BotSelectChoiceWeapon(bs, WP_TRIP_MINE, 0);
			detSelect = BotSelectChoiceWeapon(bs, WP_DET_PACK, 0);
			
			//RACC - Already planted a det pack, don't try to plant more.
			if (bs->cur_ps.hasDetPackPlanted)
			{
				detSelect = 0;
			}

			//RACC - already decided to plant mines/dets and now what correct weapon.  
			//Start trying to plant mines now.
			if (bs->plantDecided > level.time && bs->forceWeaponSelect &&
				bs->cur_ps.weapon == bs->forceWeaponSelect)
			{
				bs->doAttack = 1;
				bs->plantDecided = 0;
				bs->plantTime = level.time + BOT_PLANT_INTERVAL;
				bs->plantContinue = level.time + 500;
				bs->beStill = level.time + 500;
			}
			//RACC - decide to plant explosive
			else if (mineSelect || detSelect)
			{
				//RACC - only set if there's a floor or wall close in front of you view.
				if (BotSurfaceNear(bs))
				{
					if (!mineSelect)
					{ //if no mines use detpacks, otherwise use mines
						mineSelect = WP_DET_PACK;
					}
					else
					{
						mineSelect = WP_TRIP_MINE;
					}

					detSelect = BotSelectChoiceWeapon(bs, mineSelect, 1);

					if (detSelect && detSelect != 2)
					{ //We have it and it is now our weapon
						bs->plantDecided = level.time + 1000;
						bs->forceWeaponSelect = mineSelect;
						return;
					}
					else if (detSelect == 2)
					{
						bs->forceWeaponSelect = mineSelect;
						return;
					}
				}
			}
		}
	}
	//RACC - Deactivate the forced weapon select.
	else if (bs->plantContinue < level.time)
	{
		bs->forceWeaponSelect = 0;
	}

	//RACC - I spy the JEDIMASTER'S SABER AND IT'S LOOSE!
	if (g_gametype.integer == GT_JEDIMASTER && !bs->cur_ps.isJediMaster && bs->jmState == -1 && gJMSaberEnt && gJMSaberEnt->inuse)
	{
		vec3_t saberLen;
		float fSaberLen = 0;

		VectorSubtract(bs->origin, gJMSaberEnt->r.currentOrigin, saberLen);
		fSaberLen = VectorLength(saberLen);

		if (fSaberLen < 256)
		{
			if (OrgVisible(bs->origin, gJMSaberEnt->r.currentOrigin, bs->client))
			{
				VectorCopy(gJMSaberEnt->r.currentOrigin, bs->goalPosition);
			}
		}
	}

	//RACC - Not in beStill mode, waiting for an elevator, or dropping down onto a wp with
	//Force Jump.
	if (bs->beStill < level.time && !WaitingForNow(bs, bs->goalPosition) && !fjHalt)
	{
		VectorSubtract(bs->goalPosition, bs->origin, bs->goalMovedir);
		VectorNormalize(bs->goalMovedir);

		//RACC - Doing a nondelayed jump, stand still
		if (bs->jumpTime > level.time && bs->jDelay < level.time &&
			level.clients[bs->client].pers.cmd.upmove > 0)
		{
		//	trap_EA_Move(bs->client, bs->origin, 5000);
			bs->beStill = level.time + 200;
		}
		else
		{
			BotDirectSafeMove(bs, bs->goalMovedir, 5000);
		}

		//[BotTweaks]
		//cleaned this up to keep the traces/checks down
		if (meleestrafe && bs->meleeStrafeDisable < level.time)
		{
			StrafeTracing(bs);

			//StrafeTracing() can boost this level
			if(bs->meleeStrafeDisable < level.time)
			{
				if(bs->meleeStrafeDir)
				{
					BotDirectSafeButtonMove(bs, ACTION_MOVERIGHT);
				}
				else
				{
					BotDirectSafeButtonMove(bs, ACTION_MOVELEFT);
				}
			}
		}

		/*
		if (meleestrafe)
		{
			StrafeTracing(bs);
		}

		if (bs->meleeStrafeDir && meleestrafe && bs->meleeStrafeDisable < level.time)
		{
			BotDirectSafeButtonMove(bs, ACTION_MOVERIGHT);
		}
		else if (meleestrafe && bs->meleeStrafeDisable < level.time)
		{
			BotDirectSafeButtonMove(bs, ACTION_MOVELEFT);
		}
		*/
		//[/BotTweaks]

		//RACC - Try to jump
		if (BotTrace_Jump(bs, bs->goalPosition))
		{
			if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))
			{
				client->jetPackOn = qtrue;
				client->ps.pm_type = PM_JETPACK;
				bs->cur_ps.eFlags |= EF_JETPACK;
				bs->cur_ps.eFlags |= EF_JETPACK_ACTIVE;
				bs->cur_ps.eFlags |= EF_JETPACK_FLAMING;
				bs->jumpHoldTime = ((bs->forceJumpChargeTime - level.time)/2) + level.time;
				//bs->jumpHoldTime = level.time + 400;
			}
			bs->jumpTime = level.time + 100;
		}
		else if (BotTrace_Duck(bs, bs->goalPosition))
		{
			bs->duckTime = level.time + 100;
		}
		//RACC - Strafe around players that are in the way to the goalposition.
#ifdef BOT_STRAFE_AVOIDANCE
		else
		{
			int strafeAround = BotTrace_Strafe(bs, bs->goalPosition);

			if (strafeAround == STRAFEAROUND_RIGHT)
			{
				BotDirectSafeButtonMove(bs, ACTION_MOVERIGHT);
			}
			else if (strafeAround == STRAFEAROUND_LEFT)
			{
				BotDirectSafeButtonMove(bs, ACTION_MOVELEFT);
			}
		}
#endif
	}

#ifndef FORCEJUMP_INSTANTMETHOD
	if (bs->forceJumpChargeTime > level.time)
	{
		bs->jumpTime = 0;
	}
#endif

	if (bs->jumpPrep > level.time)
	{
		bs->forceJumpChargeTime = 0;
	}

	if (bs->forceJumpChargeTime > level.time)
	{
		bs->jumpHoldTime = ((bs->forceJumpChargeTime - level.time)/2) + level.time;
		bs->forceJumpChargeTime = 0;
	}

	if (bs->jumpHoldTime > level.time)

	{
		bs->jumpTime = bs->jumpHoldTime;
	}

	//RACC - Do jump code
	if (bs->jumpTime > level.time && bs->jDelay < level.time)
	{
		if ( bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))
		{
			client->jetPackOn = qtrue;
				client->ps.pm_type = PM_JETPACK;
				bs->cur_ps.eFlags |= EF_JETPACK;
			bs->cur_ps.eFlags |= EF_JETPACK_ACTIVE;
			bs->cur_ps.eFlags |= EF_JETPACK_FLAMING;
			bs->jumpHoldTime = ((bs->forceJumpChargeTime - level.time)/2) + level.time;
			//bs->jumpHoldTime = level.time + 400;

			if (bs->jumpHoldTime > level.time)
			{
				if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))
				{
					g_entities[bs->client].client->ps.velocity[2] = 256;
				}
				else
				{
					trap_EA_Jump(bs->client);
				}
				if (bs->wpCurrent)
				{
					if ((bs->wpCurrent->origin[2] - bs->origin[2]) < 64)
					{
						BotDirectSafeButtonMove(bs, ACTION_MOVEFORWARD);
					}
				}
				else
				{
					BotDirectSafeButtonMove(bs, ACTION_MOVEFORWARD);
				}
				if (g_entities[bs->client].client->ps.groundEntityNum == ENTITYNUM_NONE)
				{
					g_entities[bs->client].client->ps.pm_flags |= PMF_JUMP_HELD;
				}
			}
			else if (!(bs->cur_ps.pm_flags & PMF_JUMP_HELD))
			{
				if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))
				{
					g_entities[bs->client].client->ps.velocity[2] = 128;
				}
				else
				{
					trap_EA_Jump(bs->client);
				}
			}
		}
		else
		{
			if (bs->jumpHoldTime > level.time)
			{
				trap_EA_Jump(bs->client);
				if (bs->wpCurrent)
				{
					if ((bs->wpCurrent->origin[2] - bs->origin[2]) < 64)
					{
						BotDirectSafeButtonMove(bs, ACTION_MOVEFORWARD);
					}
				}
				else
				{
					BotDirectSafeButtonMove(bs, ACTION_MOVEFORWARD);
				}
				if (g_entities[bs->client].client->ps.groundEntityNum == ENTITYNUM_NONE)
				{
					g_entities[bs->client].client->ps.pm_flags |= PMF_JUMP_HELD;
				}
			}
			else if (!(bs->cur_ps.pm_flags & PMF_JUMP_HELD))
			{
				trap_EA_Jump(bs->client);
			}
		}
	}
	
	//RACC - Do couch code
	if (bs->duckTime > level.time)
	{
		trap_EA_Crouch(bs->client);
	}

	//RACC - lock onto dangerousObject and try to blast it if you're using ranged weapon and
	//not engaged with a enemy
	if ( bs->dangerousObject && bs->dangerousObject->inuse && bs->dangerousObject->health > 0 &&
		bs->dangerousObject->takedamage && (!bs->frame_Enemy_Vis || !bs->currentEnemy) &&
		(BotGetWeaponRange(bs) == BWEAPONRANGE_MID || BotGetWeaponRange(bs) == BWEAPONRANGE_LONG) &&
		bs->cur_ps.weapon != WP_DET_PACK && bs->cur_ps.weapon != WP_TRIP_MINE &&
		!bs->shootGoal )
	{
		float danLen;

		VectorSubtract(bs->dangerousObject->r.currentOrigin, bs->eye, a);

		danLen = VectorLength(a);

		if (danLen > 256)
		{
			vectoangles(a, a);
			VectorCopy(a, bs->goalAngles);

			if (Q_irand(1, 10) < 5)
			{
				bs->goalAngles[YAW] += Q_irand(0, 3);
				bs->goalAngles[PITCH] += Q_irand(0, 3);
			}
			else
			{
				bs->goalAngles[YAW] -= Q_irand(0, 3);
				bs->goalAngles[PITCH] -= Q_irand(0, 3);
			}

			if (InFieldOfVision(bs->viewangles, 30, a) &&
				EntityVisibleBox(bs->origin, NULL, NULL, bs->dangerousObject->r.currentOrigin, bs->client, bs->dangerousObject->s.number))
			{
				bs->doAttack = 1;
			}			
		}
	}

	if (PrimFiring(bs) ||
		AltFiring(bs))
	{
		friendInLOF = CheckForFriendInLOF(bs);

		if (friendInLOF)
		{
			bs->combatLaneBlockedUntil = level.time + 500;
			if (PrimFiring(bs))
			{
				KeepPrimFromFiring(bs);
			}
			if (AltFiring(bs))
			{
				KeepAltFromFiring(bs);
			}
			if (useTheForce && forceHostile)
			{
				useTheForce = 0;
			}

			//[BotTweaks]
			//not really useful here.
			/*
			if (!useTheForce && friendInLOF->client)
			{ //we have a friend here and are not currently using force powers, see if we can help them out
				if (friendInLOF->health <= 50 && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_TEAM_HEAL]][FP_TEAM_HEAL])
				{
					level.clients[bs->client].ps.fd.forcePowerSelected = FP_TEAM_HEAL;
					useTheForce = 1;
					forceHostile = 0;
				}
				else if (friendInLOF->client->ps.fd.forcePower <= 50 && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_TEAM_FORCE]][FP_TEAM_FORCE])
				{
					level.clients[bs->client].ps.fd.forcePowerSelected = FP_TEAM_FORCE;
					useTheForce = 1;
					forceHostile = 0;
				}
			}
			*/
			//[/BotTweaks]
		}
	}
	//RACC - Team force useage code
	else if (BG_IsTeamGametype(g_gametype.integer))
	{ //still check for anyone to help..
		friendInLOF = CheckForFriendInLOF(bs);
/*
		if (!useTheForce && friendInLOF)
		{
			if (friendInLOF->health <= 50 && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_TEAM_HEAL]][FP_TEAM_HEAL])
			{
				level.clients[bs->client].ps.fd.forcePowerSelected = FP_TEAM_HEAL;
				useTheForce = 1;
				forceHostile = 0;
			}
			else if (friendInLOF->client->ps.fd.forcePower <= 50 && level.clients[bs->client].ps.fd.forcePower > forcePowerNeeded[level.clients[bs->client].ps.fd.forcePowerLevel[FP_TEAM_FORCE]][FP_TEAM_FORCE])
			{
				level.clients[bs->client].ps.fd.forcePowerSelected = FP_TEAM_FORCE;
				useTheForce = 1;
				forceHostile = 0;
			}
		}
		*/
	}

	if (bs->doAttack && bs->cur_ps.weapon == WP_DET_PACK &&
		bs->cur_ps.hasDetPackPlanted)
	{ //maybe a bit hackish, but bots only want to plant one of these at any given time to avoid complications
		bs->doAttack = 0;
	}

	//RACC - "defending"
	if (bs->doAttack && bs->cur_ps.weapon == WP_SABER &&
		bs->saberDefending && bs->currentEnemy && bs->currentEnemy->client &&
		BotWeaponBlockable(bs->currentEnemy->client->ps.weapon) )
	{
		bs->doAttack = 0;
	}

	//RACC - saberlock button pressing code.
	//[BotTweaks]
	//prevent bot's from kicking your ass in saber locks when
	//sv_fps is higher
	if (bs->cur_ps.saberLockTime > level.time && bs->saberLockDebounce < level.time)
	//if (bs->cur_ps.saberLockTime > level.time)
	{
		if (rand()%10 < 5)
		{
			bs->doAttack = 1;
		}
		else
		{
			bs->doAttack = 0;
		}
		bs->saberLockDebounce = level.time + 50;
	}
	//[/BotTweaks]

	//RACC - Don't attack while trying to do a saber challenge.
	if (bs->botChallengingTime > level.time)
	{
		bs->doAttack = 0;
		bs->doAltAttack = 0;
		//[SaberSys]
		bs->doSaberThrow = 0;
		//[/SaberSys]
	}

	if (bs->cur_ps.weapon == WP_SABER &&
		bs->cur_ps.saberInFlight &&
		!bs->cur_ps.saberEntityNum)
	{ //saber knocked away, keep trying to get it back
		bs->doAttack = 1;
		bs->doAltAttack = 0;
	}

	//RACC - Do Attacks code.
	if (bs->doAttack)
	{
		trap_EA_Attack(bs->client);
	}
	else if (bs->doAltAttack)
	{
		trap_EA_Alt_Attack(bs->client);
	}


	//RACC - saber Challenging, don't use offence force powers.
	if (useTheForce && forceHostile && bs->botChallengingTime > level.time)
	{
		useTheForce = qfalse;
	}

	//RACC - Using the force.
	if (useTheForce)
	{
#ifndef FORCEJUMP_INSTANTMETHOD
		if (bs->forceJumpChargeTime > level.time)
		{
			if (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))
			{
				client->jetPackOn = qtrue;
				client->ps.pm_type = PM_JETPACK;
				bs->cur_ps.eFlags |= EF_JETPACK;
				bs->cur_ps.eFlags |= EF_JETPACK_ACTIVE;
				bs->cur_ps.eFlags |= EF_JETPACK_FLAMING;
				bs->jumpHoldTime = ((bs->forceJumpChargeTime - level.time)/2) + level.time;
			}
			level.clients[bs->client].ps.fd.forcePowerSelected = FP_LEVITATION;
			trap_EA_ForcePower(bs->client);
		}
		else
		{
#endif
			if (BotForceActionAvailable(bs, level.clients[bs->client].ps.fd.forcePowerSelected))
			{
				trap_EA_ForcePower(bs->client);
			}
#ifndef FORCEJUMP_INSTANTMETHOD
		}
#endif
	}

	MoveTowardIdealAngles(bs);
}

int gUpdateVars = 0;

/*
==================
BotAIStartFrame
==================
*/
//[BotTweaks]
extern void UpdateEditorMode(void);
//[/BotTweaks]
int BotAIStartFrame(int time) {
	int i;
	int elapsed_time, thinktime;
	int configuredThinkTime;
	int botThinkCallsThisFrame = 0;
	int activeBotSlots[MAX_CLIENTS];
	int activeBotSlotCount = 0;
	int telemetryStart = 0;
	static int local_time;
	//[BotTweak] NUAM
	//static int botlib_residual;
	//[/BotTweak]
	static int lastbotthink_time;

	if (gUpdateVars < level.time)
	{
		trap_Cvar_Update(&bot_pvstype);
		trap_Cvar_Update(&bot_camp);
		trap_Cvar_Update(&bot_attachments);
		trap_Cvar_Update(&bot_forgimmick);
		trap_Cvar_Update(&bot_honorableduelacceptance);
#ifndef FINAL_BUILD
		trap_Cvar_Update(&bot_getinthecarrr);
#endif
		//[BotTweaks]
		trap_Cvar_Update(&bot_fps);
		if (bot_fps.integer < 1 || bot_fps.integer > 125)
		{
			const int clampedFps = (bot_fps.integer < 1) ? 1 : 125;
			trap_Cvar_Set("bot_fps", va("%d", clampedFps));
			trap_Cvar_Update(&bot_fps);
		}
		//[/BotTweaks]

		//[BotTweaks]
		trap_Cvar_Update(&bot_wp_edit);
		//[/BotTweaks]

		gUpdateVars = level.time + 1000;
	}

	//[BotTweaks]
	UpdateEditorMode();
	//[/BotTweaks]

	G_CheckBotSpawn();

	//rww - addl bot frame functions
	if (gBotEdit)
	{
		trap_Cvar_Update(&bot_wp_info);
		BotWaypointRender();
	}

	UpdateEventTracker();
	//end rww

	configuredThinkTime = BotAI_GetEffectiveThinkMsec();

	//cap the bot think time
	//if the bot think time changed we should reschedule the bots
	if (configuredThinkTime != lastbotthink_time) {
		lastbotthink_time = configuredThinkTime;
		BotScheduleBotThink();
	}

	elapsed_time = time - local_time;
	local_time = time;

	if (elapsed_time > configuredThinkTime) thinktime = elapsed_time;
	else thinktime = configuredThinkTime;

	// Build the active slot list once. V27 scanned all 64 slots independently
	// for the scheduled-think and user-command passes.
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (botstates[i] && botstates[i]->inuse)
		{
			activeBotSlots[activeBotSlotCount++] = i;
		}
	}

	if (g_aiTelemetry.integer)
	{
		telemetryStart = trap_Milliseconds();
	}

	// execute scheduled bot AI
	for (i = 0; i < activeBotSlotCount; i++)
	{
		int clientNum = activeBotSlots[i];
		bot_state_t *bs = botstates[clientNum];

		bs->botthink_residual += elapsed_time;
		if (bs->botthink_residual >= thinktime)
		{
			bs->botthink_residual -= thinktime;
			if (g_entities[clientNum].client &&
				g_entities[clientNum].client->pers.connected == CON_CONNECTED)
			{
				BotAI(clientNum, (float)thinktime / 1000.0f);
				obp_aiBotThinkCalls++;
				botThinkCallsThisFrame++;
			}
			else if (g_entities[clientNum].inuse &&
				(g_entities[clientNum].r.svFlags & SVF_BOT) &&
				g_entities[clientNum].client &&
				g_entities[clientNum].client->pers.connected == CON_CONNECTING)
			{
				char command[MAX_STRING_CHARS];
				/* Delayed ClientBegin must not delay connection maintenance.
				 * Short rounds can keep the last slots queued across restarts;
				 * without console reads they time out or fill the reliable ring.
				 * BotAI already discards these presentation-only commands. Drain
				 * them while waiting, without running AI or submitting usercmds. */
				while (trap_BotGetServerCommand(clientNum, command, sizeof(command)))
				{
				}
			}
		}
	}

	if (g_aiTelemetry.integer)
	{
		int elapsed = trap_Milliseconds() - telemetryStart;
		if (elapsed < 0)
		{
			elapsed = 0;
		}
		obp_aiBotThinkLoopFrames++;
		obp_aiBotThinkLoopMsec += elapsed;
		if (elapsed > obp_aiBotThinkLoopPeakMsec)
		{
			obp_aiBotThinkLoopPeakMsec = elapsed;
		}
	}

	if ((unsigned int)botThinkCallsThisFrame > obp_aiBotThinkPeakPerFrame)
	{
		obp_aiBotThinkPeakPerFrame = (unsigned int)botThinkCallsThisFrame;
	}

	if (g_aiTelemetry.integer)
	{
		telemetryStart = trap_Milliseconds();
	}

	// execute bot user commands every frame
	for (i = 0; i < activeBotSlotCount; i++)
	{
		int clientNum = activeBotSlots[i];
		bot_state_t *bs = botstates[clientNum];

		if (!g_entities[clientNum].client ||
			g_entities[clientNum].client->pers.connected != CON_CONNECTED)
		{
			continue;
		}

		BotUpdateInput(bs, time, elapsed_time);
		trap_BotUserCommand(bs->client, &bs->lastucmd);
	}

	if (g_aiTelemetry.integer)
	{
		int elapsed = trap_Milliseconds() - telemetryStart;
		if (elapsed < 0)
		{
			elapsed = 0;
		}
		obp_aiBotInputLoopFrames++;
		obp_aiBotInputLoopMsec += elapsed;
		if (elapsed > obp_aiBotInputLoopPeakMsec)
		{
			obp_aiBotInputLoopPeakMsec = elapsed;
		}
	}

	return qtrue;
}

/*
==============
BotAISetup
==============
*/
int BotAISetup( int restart ) {
	//rww - new bot cvars..
	trap_Cvar_Register(&bot_forcepowers, "bot_forcepowers", "1", CVAR_CHEAT);
	trap_Cvar_Register(&bot_forgimmick, "bot_forgimmick", "0", CVAR_CHEAT);
	trap_Cvar_Register(&bot_honorableduelacceptance, "bot_honorableduelacceptance", "0", CVAR_CHEAT);
	trap_Cvar_Register(&bot_pvstype, "bot_pvstype", "1", CVAR_CHEAT);
#ifndef FINAL_BUILD
	trap_Cvar_Register(&bot_getinthecarrr, "bot_getinthecarrr", "0", 0);
#endif

#ifdef _DEBUG
	trap_Cvar_Register(&bot_nogoals, "bot_nogoals", "0", CVAR_CHEAT);
	trap_Cvar_Register(&bot_debugmessages, "bot_debugmessages", "0", CVAR_CHEAT);
#endif

	trap_Cvar_Register(&bot_attachments, "bot_attachments", "1", 0);
	trap_Cvar_Register(&bot_camp, "bot_camp", "1", 0);

	trap_Cvar_Register(&bot_wp_info, "bot_wp_info", "1", 0);
	trap_Cvar_Register(&bot_wp_edit, "bot_wp_edit", "0", CVAR_CHEAT);
	trap_Cvar_Register(&bot_wp_clearweight, "bot_wp_clearweight", "1", 0);
	//[BotTweaks]
	//turned off the auto correction stuff because it sucks.
	trap_Cvar_Register(&bot_wp_distconnect, "bot_wp_distconnect", "0", 0);
	trap_Cvar_Register(&bot_wp_visconnect, "bot_wp_visconnect", "0", 0);
	//trap_Cvar_Register(&bot_wp_distconnect, "bot_wp_distconnect", "1", 0);
	//trap_Cvar_Register(&bot_wp_visconnect, "bot_wp_visconnect", "1", 0);

	//frame rate for Bot AI updates
	trap_Cvar_Register(&bot_fps, "bot_fps", "20", CVAR_ARCHIVE);

	//controls the clientNum of the player that receives the waypoint editor info.
	trap_Cvar_Register(&bot_wp_editornumber, "bot_wp_editornumber", "0", 0);
	//[/BotTweaks]

	trap_Cvar_Update(&bot_forcepowers);
	//end rww

	//if the game is restarted for a tournament
	if (restart) {
		return qtrue;
	}

	//initialize the bot states
	memset( botstates, 0, sizeof(botstates) );

	if (!trap_BotLibSetup())
	{
		return qfalse; //wts?!
	}

	return qtrue;
}

/*
==============
BotAIShutdown
==============
*/
int BotAIShutdown( int restart ) {

	int i;

	//if the game is restarted for a tournament
	if ( restart ) {
		//shutdown all the bots in the botlib
		for (i = 0; i < MAX_CLIENTS; i++) {
			if (botstates[i] && botstates[i]->inuse) {
				//[Linux] g++ type cast fix.
				BotAIShutdownClient(botstates[i]->client, (qboolean) restart);
				//BotAIShutdownClient(botstates[i]->client, restart);
				//[/Linux]
			}
		}
		//don't shutdown the bot library
	}
	else {
		trap_BotLibShutdown();
	}
	return qtrue;
}



 // -----------------------------------------------------------------
 // TAB bot order support (kept for compatibility with g_cmds.c)
 // -----------------------------------------------------------------
 static char *BotOrderNames[BOTORDER_MAX] =
 {
     "none",                     // BOTORDER_NONE
     "kneel before",             // BOTORDER_KNEELBEFOREZOD
     "attack",                   // BOTORDER_ATTACK
     "compete objectives",       // BOTORDER_OBJECTIVE
     "play JediMaster",          // BOTORDER_JEDIMASTER
     "enter a saber duel with"   // BOTORDER_SABERDUELCHALLENGE
 };

 void TAB_BotOrder(gentity_t *orderer, gentity_t *orderee, int order, gentity_t *objective)
 {
     bot_state_t *bs;

     if (!orderer || !orderee || !orderer->client || !orderee->client || !(orderee->r.svFlags & SVF_BOT))
     {
         return;
     }

     bs = BotAI_GetState(orderee->client->ps.clientNum);
     if (!bs)
     {
         return;
     }

     // Orders with objective entities
     if (order == BOTORDER_KNEELBEFOREZOD ||
         order == BOTORDER_SABERDUELCHALLENGE ||
         (order == BOTORDER_SEARCHANDDESTROY && objective))
     {
         if (!objective)
         {
             return;
         }

         bs->botOrder = order;
         bs->orderEntity = objective;
         bs->ordererNum = orderer->client->ps.clientNum;

         if (objective->client)
         {
             G_Printf("%s ordered %s to %s %s\n",
                 orderer->client->pers.netname,
                 orderee->client->pers.netname,
                 BotOrderNames[order],
                 objective->client->pers.netname);
         }
     }
     else if (order == BOTORDER_SEARCHANDDESTROY)
     {
         bs->botOrder = order;
         bs->orderEntity = NULL;
         bs->ordererNum = orderer->client->ps.clientNum;

         G_Printf("%s ordered %s to %s\n",
             orderer->client->pers.netname,
             orderee->client->pers.netname,
             BotOrderNames[order]);
     }
     else
     {
         return;
     }

     BotDoChat(bs, "OrderAccepted", 1);
 }


void TAB_BotSaberDuelChallenged(gentity_t *bot, gentity_t *player)
 { // Handle when player challenges this bot to a saber duel.
     bot_state_t *bs;

     if (!bot || !player)
     {
         return;
     }

     bs = BotAI_GetState(bot->s.number);
     if (!bs)
     {
         return;
     }

     if (!bot_honorableduelacceptance.integer)
     { // don't accept duel challenges if bots aren't supposed to.
         return;
     }

     // Don't accept if preoccupied or carrying an objective.
     if (bs->botOrder != BOTORDER_NONE)
     {
         return;
     }

     if (CarryingCapObjective(bs))
     {
         return;
     }

     // Accept duel by switching to the temporary duel tactic.
     bs->currentTactic = BOTORDER_SABERDUELCHALLENGE;
     bs->tacticEntity = player;

     // Debounce so it doesn't instantly accept (matches old TAB behavior).
     bs->MiscBotFlags |= BOTFLAG_SABERCHALLENGED;
     bs->miscBotFlagsTimer = level.time + Q_irand(2000, 5000);
 }

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_ai_main
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_ai_main
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */

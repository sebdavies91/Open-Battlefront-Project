#include "b_local.h"
#include "g_nav.h"

qboolean FlyingCreature(gentity_t *ent);
qboolean NAV_CheckAhead( gentity_t *self, vec3_t end, trace_t *trace, int clipmask );
qboolean NAV_TestForBlocked( gentity_t *self, gentity_t *goal, gentity_t *blocker, float distance, int *flags );

void G_Line( vec3_t start, vec3_t end, vec3_t color, float alpha );
void G_Cube( vec3_t mins, vec3_t maxs, vec3_t color, float alpha );
void G_CubeOutline( vec3_t mins, vec3_t maxs, int time, unsigned int color, float alpha );
void G_DrawEdge( vec3_t start, vec3_t end, int type );
void G_DrawNode( vec3_t origin, int type );
void G_DrawCombatPoint( vec3_t origin, int type );
void TAG_ShowTags( int flags );

/*
 * OBP R81: macro-route step cache.
 *
 * NAVNEW_MoveToGoal still performs live collision avoidance and blocked-edge
 * checks every call.  This cache only reuses the expensive graph-selected next
 * node for a very short interval while the NPC, goal entity and both waypoints
 * remain unchanged and neither endpoint has moved far enough to invalidate the
 * route context.
 */
typedef struct
{
	gNPC_t *npcInfo;
	int goalEntNum;
	int startWaypoint;
	int goalWaypoint;
	int bestNode;
	int validUntil;
	vec3_t selfOrigin;
	vec3_t goalOrigin;
} obpNpcRouteStepCache_t;

static obpNpcRouteStepCache_t obp_npcRouteStepCache[MAX_GENTITIES];

/*
 * OBP R83: local collision-side cache.
 *
 * The forward/body collision test remains live on every NAVNEW_AvoidCollision
 * call. Only a previously VERIFIED clear sidestep is reused briefly while the
 * same NPC/blocker pair has barely moved. Repeated shove traces are also
 * deferred briefly after both shove directions just failed and nobody moved.
 *
 * This cache never changes goalEntity, client->leader or originalactivator.
 * CLASS_SQUADTEAM/Seeker followers therefore keep following their owner exactly
 * as before; Force Corruption remains the gameplay path that can alter that
 * ownership/follow relationship.
 */
#define OBP_NPC_AVOID_SIDE_CACHE_BASE_MSEC   70
#define OBP_NPC_AVOID_SIDE_CACHE_JITTER_MSEC 31
#define OBP_NPC_AVOID_SIDE_CACHE_MOVE_SQR    (12.0f * 12.0f)
#define OBP_NPC_PUSH_RETRY_BASE_MSEC          120
#define OBP_NPC_PUSH_RETRY_JITTER_MSEC        63
#define OBP_NPC_PUSH_RETRY_MOVE_SQR           (16.0f * 16.0f)

typedef struct
{
    gNPC_t *npcInfo;
    int blockerEntNum;
    int side;
    int sampleTime;
    int validUntil;
    vec3_t selfOrigin;
    vec3_t blockerOrigin;
    vec3_t moveDir;
} obpNpcAvoidSideCache_t;

typedef struct
{
    gNPC_t *npcInfo;
    int blockerEntNum;
    int sampleTime;
    int retryAfter;
    vec3_t selfOrigin;
    vec3_t blockerOrigin;
} obpNpcPushRetryCache_t;

static obpNpcAvoidSideCache_t obp_npcAvoidSideCache[MAX_GENTITIES];
static obpNpcPushRetryCache_t obp_npcPushRetryCache[MAX_GENTITIES];

unsigned int obp_aiNpcAvoidFrontChecks = 0;
unsigned int obp_aiNpcAvoidSideTraceChecks = 0;
unsigned int obp_aiNpcAvoidSideCacheHits = 0;
unsigned int obp_aiNpcPushTraceChecks = 0;
unsigned int obp_aiNpcPushRetrySkips = 0;

static qboolean NAVNEW_OBPReuseSideStep(gentity_t *self, gentity_t *blocker, vec3_t movedir)
{
    obpNpcAvoidSideCache_t *cache;
    int entNum;

    if (!self || !self->NPC || !blocker || !movedir || self->NPC->sideStepHoldTime <= level.time)
    {
        return qfalse;
    }
    entNum = self->s.number;
    if (entNum < 0 || entNum >= MAX_GENTITIES)
    {
        return qfalse;
    }
    cache = &obp_npcAvoidSideCache[entNum];
    if (cache->sampleTime > level.time || cache->validUntil <= level.time ||
        cache->npcInfo != self->NPC || cache->blockerEntNum != blocker->s.number ||
        cache->side != self->NPC->lastSideStepSide)
    {
        return qfalse;
    }
    if (DistanceSquared(cache->selfOrigin, self->r.currentOrigin) > OBP_NPC_AVOID_SIDE_CACHE_MOVE_SQR ||
        DistanceSquared(cache->blockerOrigin, blocker->r.currentOrigin) > OBP_NPC_AVOID_SIDE_CACHE_MOVE_SQR)
    {
        return qfalse;
    }

    VectorCopy(cache->moveDir, movedir);
    obp_aiNpcAvoidSideCacheHits++;
    return qtrue;
}

static void NAVNEW_OBPStoreSideStep(gentity_t *self, gentity_t *blocker, const vec3_t movedir)
{
    obpNpcAvoidSideCache_t *cache;
    int entNum;

    if (!self || !self->NPC || !blocker || !movedir)
    {
        return;
    }
    entNum = self->s.number;
    if (entNum < 0 || entNum >= MAX_GENTITIES)
    {
        return;
    }
    cache = &obp_npcAvoidSideCache[entNum];
    cache->npcInfo = self->NPC;
    cache->blockerEntNum = blocker->s.number;
    cache->side = self->NPC->lastSideStepSide;
    cache->sampleTime = level.time;
    cache->validUntil = level.time + OBP_NPC_AVOID_SIDE_CACHE_BASE_MSEC +
        ((entNum * 13) & OBP_NPC_AVOID_SIDE_CACHE_JITTER_MSEC);
    VectorCopy(self->r.currentOrigin, cache->selfOrigin);
    VectorCopy(blocker->r.currentOrigin, cache->blockerOrigin);
    VectorCopy(movedir, cache->moveDir);
}

static void NAVNEW_OBPInvalidateSideStep(const gentity_t *self)
{
    int entNum;
    if (!self)
    {
        return;
    }
    entNum = self->s.number;
    if (entNum >= 0 && entNum < MAX_GENTITIES)
    {
        obp_npcAvoidSideCache[entNum].validUntil = 0;
    }
}

static qboolean NAVNEW_OBPDeferFailedPush(gentity_t *self, gentity_t *blocker)
{
    obpNpcPushRetryCache_t *cache;
    int entNum;

    if (!self || !self->NPC || !blocker)
    {
        return qfalse;
    }
    entNum = self->s.number;
    if (entNum < 0 || entNum >= MAX_GENTITIES)
    {
        return qfalse;
    }
    cache = &obp_npcPushRetryCache[entNum];
    if (cache->sampleTime > level.time || cache->retryAfter <= level.time ||
        cache->npcInfo != self->NPC || cache->blockerEntNum != blocker->s.number)
    {
        return qfalse;
    }
    if (DistanceSquared(cache->selfOrigin, self->r.currentOrigin) > OBP_NPC_PUSH_RETRY_MOVE_SQR ||
        DistanceSquared(cache->blockerOrigin, blocker->r.currentOrigin) > OBP_NPC_PUSH_RETRY_MOVE_SQR)
    {
        return qfalse;
    }

    obp_aiNpcPushRetrySkips++;
    return qtrue;
}

static void NAVNEW_OBPStoreFailedPush(gentity_t *self, gentity_t *blocker)
{
    obpNpcPushRetryCache_t *cache;
    int entNum;

    if (!self || !self->NPC || !blocker)
    {
        return;
    }
    entNum = self->s.number;
    if (entNum < 0 || entNum >= MAX_GENTITIES)
    {
        return;
    }
    cache = &obp_npcPushRetryCache[entNum];
    cache->npcInfo = self->NPC;
    cache->blockerEntNum = blocker->s.number;
    cache->sampleTime = level.time;
    cache->retryAfter = level.time + OBP_NPC_PUSH_RETRY_BASE_MSEC +
        ((entNum * 19) & OBP_NPC_PUSH_RETRY_JITTER_MSEC);
    VectorCopy(self->r.currentOrigin, cache->selfOrigin);
    VectorCopy(blocker->r.currentOrigin, cache->blockerOrigin);
}

static void NAVNEW_OBPClearPushRetry(const gentity_t *self)
{
    int entNum;
    if (!self)
    {
        return;
    }
    entNum = self->s.number;
    if (entNum >= 0 && entNum < MAX_GENTITIES)
    {
        obp_npcPushRetryCache[entNum].retryAfter = 0;
    }
}

unsigned int obp_aiNpcRouteQueries = 0;
unsigned int obp_aiNpcRouteCacheHits = 0;
unsigned int obp_aiNpcRouteRebuilds = 0;

void NAVNEW_OBPResetRouteCache(void)
{
	memset(obp_npcRouteStepCache, 0, sizeof(obp_npcRouteStepCache));
	obp_aiNpcRouteQueries = 0;
	obp_aiNpcRouteCacheHits = 0;
	obp_aiNpcRouteRebuilds = 0;
	obp_aiNpcAvoidFrontChecks = 0;
	obp_aiNpcAvoidSideTraceChecks = 0;
	obp_aiNpcAvoidSideCacheHits = 0;
	obp_aiNpcPushTraceChecks = 0;
	obp_aiNpcPushRetrySkips = 0;
	memset(obp_npcAvoidSideCache, 0, sizeof(obp_npcAvoidSideCache));
	memset(obp_npcPushRetryCache, 0, sizeof(obp_npcPushRetryCache));
}

void NAVNEW_OBPInvalidateRouteStep(const gentity_t *self)
{
	int entNum;

	if (!self)
	{
		return;
	}
	entNum = self->s.number;
	if (entNum >= 0 && entNum < MAX_GENTITIES)
	{
		obp_npcRouteStepCache[entNum].validUntil = 0;
	}
}

static qboolean NAVNEW_OBPGetCachedRouteStep(gentity_t *self, int *bestNode)
{
	obpNpcRouteStepCache_t *cache;
	gentity_t *goal;
	int entNum;

	if (!self || !self->NPC || !self->NPC->goalEntity || !bestNode)
	{
		return qfalse;
	}
	goal = self->NPC->goalEntity;
	entNum = self->s.number;
	if (entNum < 0 || entNum >= MAX_GENTITIES)
	{
		return qfalse;
	}

	obp_aiNpcRouteQueries++;
	cache = &obp_npcRouteStepCache[entNum];
	if (cache->validUntil <= level.time || cache->npcInfo != self->NPC ||
		cache->goalEntNum != goal->s.number || cache->startWaypoint != self->waypoint ||
		cache->goalWaypoint != goal->waypoint || cache->bestNode == WAYPOINT_NONE)
	{
		return qfalse;
	}
	if (DistanceSquared(cache->selfOrigin, self->r.currentOrigin) > (96.0f * 96.0f) ||
		DistanceSquared(cache->goalOrigin, goal->r.currentOrigin) > (160.0f * 160.0f))
	{
		return qfalse;
	}

	*bestNode = cache->bestNode;
	obp_aiNpcRouteCacheHits++;
	return qtrue;
}

static void NAVNEW_OBPStoreRouteStep(gentity_t *self, int bestNode)
{
	obpNpcRouteStepCache_t *cache;
	gentity_t *goal;
	int entNum;

	if (!self || !self->NPC || !self->NPC->goalEntity || bestNode == WAYPOINT_NONE)
	{
		return;
	}
	goal = self->NPC->goalEntity;
	entNum = self->s.number;
	if (entNum < 0 || entNum >= MAX_GENTITIES)
	{
		return;
	}

	cache = &obp_npcRouteStepCache[entNum];
	cache->npcInfo = self->NPC;
	cache->goalEntNum = goal->s.number;
	cache->startWaypoint = self->waypoint;
	cache->goalWaypoint = goal->waypoint;
	cache->bestNode = bestNode;
	cache->validUntil = level.time + 120 + ((entNum * 17) & 63);
	VectorCopy(self->r.currentOrigin, cache->selfOrigin);
	VectorCopy(goal->r.currentOrigin, cache->goalOrigin);
}

qboolean NAV_CheckNodeFailedForEnt( gentity_t *ent, int nodeNum )
{
	int j;

	//FIXME: must be a better way to do this
	for ( j = 0; j < MAX_FAILED_NODES; j++ )
	{
		if ( ent->failedWaypoints[j] == nodeNum+1 )//+1 because 0 is a valid nodeNum, but also the default
		{//we failed against this node
			return qtrue;
		}
	}
	return qfalse;
}
/*
-------------------------
NPC_UnBlocked
-------------------------
*/
void NPC_ClearBlocked( gentity_t *self )
{
	if ( self->NPC == NULL )
		return;

	//self->NPC->aiFlags &= ~NPCAI_BLOCKED;
	self->NPC->blockingEntNum = ENTITYNUM_NONE;
}

void NPC_SetBlocked( gentity_t *self, gentity_t *blocker )
{
	if ( self->NPC == NULL )
		return;

	//self->NPC->aiFlags |= NPCAI_BLOCKED;
	self->NPC->blockedSpeechDebounceTime = level.time + MIN_BLOCKED_SPEECH_TIME + ( random() * 4000 );
	self->NPC->blockingEntNum = blocker->s.number;
}

/*
-------------------------
NAVNEW_ClearPathBetweenPoints
-------------------------
*/
int NAVNEW_ClearPathBetweenPoints(vec3_t start, vec3_t end, vec3_t mins, vec3_t maxs, int ignore, int clipmask)
{
	trace_t	trace;

	//Test if they're even conceivably close to one another
	if ( !trap_InPVS( start, end ) )
	{
		return ENTITYNUM_WORLD;
	}

	trap_Trace( &trace, start, mins, maxs, end, ignore, clipmask );

	//if( ( ( trace.startsolid == false ) && ( trace.allsolid == false ) ) && ( trace.fraction < 1.0f ) )
	//{//FIXME: check for drops?
	//FIXME: if startsolid or allsolid, then the path isn't clear... but returning ENTITYNUM_NONE indicates to CheckFailedEdge that is is clear...?
		return trace.entityNum;
	//}

	//return ENTITYNUM_NONE;
}

/*
-------------------------
NAVNEW_PushBlocker
-------------------------
*/
void NAVNEW_PushBlocker( gentity_t *self, gentity_t *blocker, vec3_t right, qboolean setBlockedInfo )
{//try pushing blocker to one side
	trace_t	tr;
	vec3_t	mins, end;
	float	rightSucc, leftSucc, moveamt;

	if ( self->NPC->shoveCount > 30 )
	{//don't push for more than 3 seconds;
		return;
	}

	if ( blocker->s.eType == ET_PLAYER && !(blocker->r.svFlags & SVF_BOT) )
	{//human-controlled players keep control of their movement
		return;
	}

	if (blocker->client && blocker->client->ps.groundEntityNum >= 0 &&
		blocker->client->ps.groundEntityNum < ENTITYNUM_WORLD &&
		g_entities[blocker->client->ps.groundEntityNum].s.eType == ET_MOVER)
		return;

	if ( !blocker->client || !VectorCompare( blocker->client->pushVec, vec3_origin ) )
	{//someone else is pushing him, wait until they give up?
		return;
	}

	/* OBP R83: same failed shove + essentially unchanged positions = wait a
	 * few milliseconds instead of spending the same two traces again. */
	if ( NAVNEW_OBPDeferFailedPush( self, blocker ) )
	{
		return;
	}

	VectorCopy( blocker->r.mins, mins );
	mins[2] = fminf(mins[2] + STEPSIZE, self->r.maxs[2]);

	moveamt = (self->r.maxs[1] + blocker->r.maxs[1]) * 1.2;//yes, magic number
	// A two-second shove outlived its clearance check and could walk an AI
	// blocker off a bridge after BotUpdateInput had already checked its route.
	// Re-evaluate the shove every 200 ms, including support over its short travel
	// and a braking margin. ClientThink also checks the composed walk + push.
	const qboolean checkGround = blocker->client->ps.pm_type == PM_NORMAL &&
		blocker->client->ps.groundEntityNum != ENTITYNUM_NONE &&
		!blocker->m_pVehicle && !blocker->client->ps.m_iVehicleNum && !FlyingCreature(blocker);
	const float pushReach = fminf(192.0f, moveamt * 0.2f + 24.0f);

	VectorMA( blocker->r.currentOrigin, -moveamt, right, end );
	obp_aiNpcPushTraceChecks++;
	trap_Trace( &tr, blocker->r.currentOrigin, mins, blocker->r.maxs, end, blocker->s.number, blocker->clipmask|CONTENTS_BOTCLIP);
	if ( !tr.startsolid && !tr.allsolid )
	{
		leftSucc = tr.fraction;
	}
	else
	{
		leftSucc = 0.0f;
	}
	
	if (checkGround && leftSucc > 0.0f) {
		vec3_t direction;
		VectorScale(right, -1.0f, direction);
		if (!G_CheckGroundPath(blocker, direction, pushReach, STEPSIZE * 2))
			leftSucc = 0.0f;
	}

	if ( leftSucc >= 1.0f )
	{//it's clear, shove him that way
		VectorScale( right, -moveamt, blocker->client->pushVec );
		blocker->client->pushVecTime = level.time + 200;
		NAVNEW_OBPClearPushRetry( self );
	}
	else
	{
		VectorMA( blocker->r.currentOrigin, moveamt, right, end );
		obp_aiNpcPushTraceChecks++;
		trap_Trace( &tr, blocker->r.currentOrigin, mins, blocker->r.maxs, end, blocker->s.number, blocker->clipmask|CONTENTS_BOTCLIP );
		if ( !tr.startsolid && !tr.allsolid )
		{
			rightSucc = tr.fraction;
		}
		else
		{
			rightSucc = 0.0f;
		}
		
		if (checkGround && rightSucc > 0.0f &&
			!G_CheckGroundPath(blocker, right, pushReach, STEPSIZE * 2))
			rightSucc = 0.0f;

		if ( leftSucc == 0.0f && rightSucc == 0.0f )
		{//both sides failed
			if ( d_patched.integer )
			{//use patch-style navigation
				blocker->client->pushVecTime = 0;
			}
			NAVNEW_OBPStoreFailedPush( self, blocker );
			return;
		}

		if ( rightSucc >= 1.0f )
		{//it's clear, shove him that way
			VectorScale( right, moveamt, blocker->client->pushVec );
			blocker->client->pushVecTime = level.time + 200;
		NAVNEW_OBPClearPushRetry( self );
		}
		//if neither are enough, we probably can't get around him, but keep trying
		else if ( leftSucc >= rightSucc )
		{//favor the left, all things being equal
			VectorScale( right, -moveamt, blocker->client->pushVec );
			blocker->client->pushVecTime = level.time + 200;
		NAVNEW_OBPClearPushRetry( self );
		}
		else
		{
			VectorScale( right, moveamt, blocker->client->pushVec );
			blocker->client->pushVecTime = level.time + 200;
		NAVNEW_OBPClearPushRetry( self );
		}
	}

	if ( setBlockedInfo )
	{
		//we tried pushing
		self->NPC->shoveCount++;
	}
}

// Keep a projected endpoint slightly outside its walkable support plane.
// An exactly tangent trace can hit the same floor at fraction zero because
// floating-point rounding puts it just inside the collision solver's skin.
// Only the endpoint gets this one-eighth-unit normal separation: the entire
// standing hull is still swept from the original contact, without skipping it.
static float G_WalkableSlopeRise(const vec3_t travel, const vec3_t normal)
{
	return (0.125f - travel[0] * normal[0] - travel[1] * normal[1]) / normal[2];
}

// A short AI probe follows the same walkable world planes as the movement
// solver. It never advances through actors, botclip, movers or steep surfaces.
// This only queries geometry; it does not move the entity or alter its velocity.
void G_TraceWalkableSlope(gentity_t *self, const vec3_t start, const vec3_t end,
	int mask, trace_t *trace)
{
	vec3_t from, to, remaining;
	VectorCopy(start, from);
	VectorCopy(end, to);
	for (int segment = 0; segment < 4; ++segment) {
		trap_Trace(trace, from, self->r.mins, self->r.maxs, to, self->s.number, mask);
		if (trace->startsolid || trace->allsolid || trace->fraction >= 1.0f ||
			trace->entityNum != ENTITYNUM_WORLD || trace->plane.normal[2] < 0.7f ||
			(trace->contents & CONTENTS_BOTCLIP))
			return;
		VectorSubtract(to, trace->endpos, remaining);
		if (remaining[0] * remaining[0] + remaining[1] * remaining[1] < 0.0001f)
			return;
		// Preserve horizontal travel while climbing the actual hit plane.
		const float rise = G_WalkableSlopeRise(remaining, trace->plane.normal);
		if (rise <= remaining[2])
			return;
		VectorCopy(trace->endpos, from);
		to[2] = from[2] + rise;
	}
}

static qboolean G_FindCrowdRampStepAt(gentity_t *self, const vec3_t origin, const vec3_t dir,
	float distance, float drop, int mask, vec3_t endpoint, trace_t *obstruction)
{
	// Airborne actors, head dismounts and moving platforms keep the existing
	// landing probe. Only ordinary world-supported infantry follows terrain.
	if (self->client->ps.groundEntityNum != ENTITYNUM_WORLD || self->m_pVehicle ||
		self->client->ps.m_iVehicleNum || self->client->ps.pm_type != PM_NORMAL ||
		distance <= 0.0f || drop < 0.0f)
		return qfalse;

	vec3_t travel = {distance * dir[0], distance * dir[1], 0};
	float length = VectorLength(travel);
	// Normalizing a diagonal can round an exact 192-unit query upward by
	// a few float ULPs. Accept only that arithmetic roundoff, then clamp the
	// trace distance back to the original bound. Every hull, floor and drop
	// check below still runs; a genuinely longer connection is rejected.
	if (!(length >= 0.001f && length <= 192.0f + 0.0001f))
		return qfalse;
	if (length > 192.0f) {
		VectorScale(travel, 192.0f / length, travel);
		length = 192.0f;
	}
	const int steps = (int)ceilf(length / 16.0f);
	VectorScale(travel, 1.0f / steps, travel);
	vec3_t current, end, floor;
	trace_t ground, move;
	VectorCopy(origin, current);
	VectorCopy(current, floor);
	floor[2] -= 2.0f;
	trap_Trace(&ground, current, self->r.mins, self->r.maxs, floor, self->s.number, mask);
	if (obstruction) *obstruction = ground;
	if (ground.startsolid || ground.allsolid || ground.fraction >= 1.0f ||
		ground.entityNum != ENTITYNUM_WORLD || ground.plane.normal[2] < 0.7f ||
		(ground.contents & (CONTENTS_BOTCLIP | CONTENTS_LAVA | CONTENTS_SLIME)))
		return qfalse;

	for (int step = 0; step < steps; ++step) {
		VectorAdd(current, travel, end);
		end[2] = current[2] + G_WalkableSlopeRise(travel, ground.plane.normal);
		G_TraceWalkableSlope(self, current, end, mask, &move);
		if (obstruction) *obstruction = move;
		float stepLift = 0.0f;
		if (move.startsolid || move.allsolid)
			return qfalse;
		if (move.fraction < 1.0f) {
			// Pmove may step over a low world riser on a ramp. Check the
			// whole hull upwards, then at the actual clear height, rather
			// than ignoring the feet or lifting through an actor/ceiling.
			if (move.entityNum != ENTITYNUM_WORLD || move.plane.normal[2] < 0.0f ||
				move.plane.normal[2] >= 0.7f || (move.contents & CONTENTS_BOTCLIP))
				return qfalse;
			vec3_t raised, stepEnd;
			trace_t up;
			VectorCopy(current, raised);
			raised[2] += STEPSIZE;
			trap_Trace(&up, current, self->r.mins, self->r.maxs, raised, self->s.number, mask);
			if (obstruction) *obstruction = up;
			if (up.startsolid || up.allsolid || (up.fraction < 1.0f &&
				(up.entityNum != ENTITYNUM_WORLD || (up.contents & CONTENTS_BOTCLIP))))
				return qfalse;
			stepLift = up.endpos[2] - current[2];
			if (stepLift <= 0.0f)
				return qfalse;
			VectorCopy(end, stepEnd);
			stepEnd[2] = up.endpos[2];
			G_TraceWalkableSlope(self, up.endpos, stepEnd, mask, &move);
			if (obstruction) *obstruction = move;
			if (move.startsolid || move.allsolid || move.fraction < 1.0f)
				return qfalse;
		}

		VectorCopy(move.endpos, floor);
		floor[2] -= drop + stepLift + 0.25f;
		trap_Trace(&ground, move.endpos, self->r.mins, self->r.maxs, floor, self->s.number, mask);
		if (obstruction) *obstruction = ground;
		if (ground.startsolid || ground.allsolid || ground.fraction >= 1.0f ||
			ground.entityNum != ENTITYNUM_WORLD || ground.plane.normal[2] < 0.7f ||
			(ground.contents & (CONTENTS_BOTCLIP | CONTENTS_LAVA | CONTENTS_SLIME)) ||
			current[2] - ground.endpos[2] > drop + 0.25f)
			return qfalse;
		// A projected downhill plane is not permission to fall farther than
		// the caller allowed. Verify each short supported segment, including
		// hazardous contents at the feet, instead of enlarging the drop bound.
		vec3_t feet;
		VectorCopy(ground.endpos, feet);
		feet[2] += self->r.mins[2] + 1.0f;
		if (trap_PointContents(feet, self->s.number) & (CONTENTS_LAVA | CONTENTS_SLIME))
			return qfalse;
		VectorCopy(ground.endpos, current);
	}
	if (endpoint) VectorCopy(current, endpoint);
	return qtrue;
}

// Check both body clearance and a walkable landing. Flat traffic retains its
// two-trace fast path; grounded ramps use bounded full-hull support samples.
qboolean G_FindCrowdStepWithTrace(gentity_t *self, const vec3_t dir, float distance, float drop,
	trace_t *obstruction)
{
	trace_t tr;
	vec3_t start, end, floor, mins;
	VectorCopy(self->client->ps.origin, start);
	VectorCopy(self->r.mins, mins);
	mins[2] = fminf(mins[2] + STEPSIZE, self->r.maxs[2]);
	VectorMA(start, distance, dir, end);
	int mask = self->clipmask | CONTENTS_BODY | CONTENTS_BOTCLIP;
	trap_Trace(&tr, start, mins, self->r.maxs, end, self->s.number, mask);
	if (obstruction) *obstruction = tr;
	if (tr.startsolid || tr.allsolid)
		return qfalse;
	if (tr.fraction < 1.0f) {
		if (tr.entityNum != ENTITYNUM_WORLD || tr.plane.normal[2] < 0.0f ||
			(tr.contents & CONTENTS_BOTCLIP))
			return qfalse;
		// A look-ahead can span several individually walkable stair risers.
		// Lifting the feet once cannot clear the whole flight, and the next
		// riser's vertical normal does not make it an impassable wall. Let
		// the bounded full-hull up/forward/down sweeps prove each step.
		return G_FindCrowdRampStepAt(self, self->client->ps.origin, dir, distance, drop, mask, NULL, obstruction);
	}
	VectorCopy(end, floor);
	floor[2] -= drop + STEPSIZE;
	trap_Trace(&tr, end, mins, self->r.maxs, floor, self->s.number, mask);
	if (obstruction) *obstruction = tr;
	if (!tr.startsolid && !tr.allsolid && tr.fraction < 1.0f && tr.plane.normal[2] >= 0.7f &&
		(tr.entityNum == ENTITYNUM_WORLD || (tr.entityNum >= 0 && tr.entityNum < ENTITYNUM_WORLD &&
		!g_entities[tr.entityNum].client))) {
		if (tr.entityNum == ENTITYNUM_WORLD && tr.plane.normal[2] < 0.999f &&
			self->client->ps.groundEntityNum == ENTITYNUM_WORLD && !self->m_pVehicle &&
			!self->client->ps.m_iVehicleNum && self->client->ps.pm_type == PM_NORMAL)
			return G_FindCrowdRampStepAt(self, self->client->ps.origin, dir, distance, drop, mask, NULL, obstruction);
		return qtrue;
	}
	// A flight may begin on a flat landing. If the endpoint is inside a
	// later tread, retry the same bounded stair/ramp walk from that support.
	return G_FindCrowdRampStepAt(self, self->client->ps.origin, dir, distance, drop, mask, NULL, obstruction);
}

qboolean G_FindCrowdStep(gentity_t *self, const vec3_t dir, float distance, float drop)
{
	return G_FindCrowdStepWithTrace(self, dir, distance, drop, NULL);
}

// Inspect the support underneath a ground movement command, not only its far
// endpoint. The standing collision hull can overlap a bridge edge (or another
// actor) while its center is already over empty space. A small central footprint
// catches that loss of support without demanding floor under an entire strafe
// fan on a narrow bridge. This is a query only; Pmove still owns all collisions.
qboolean G_CheckGroundPathAt(gentity_t *self, const vec3_t origin, const vec3_t direction, float distance, float drop)
{
	if (!self || !self->client || !(distance >= 0.0f && distance <= 192.0f) ||
		!(drop >= 0.0f))
		return qfalse;
	vec3_t dir = {direction[0], direction[1], 0};
	if (!(VectorNormalize(dir) > 0.0f))
		return distance == 0.0f;
	if (distance == 0.0f)
		return qtrue;

	const int mask = (self->clipmask | MASK_SOLID | CONTENTS_BOTCLIP |
		CONTENTS_LAVA | CONTENTS_SLIME) & ~(CONTENTS_BODY | CONTENTS_CORPSE);
	const int hazards = CONTENTS_BOTCLIP | CONTENTS_LAVA | CONTENTS_SLIME;
	const vec3_t mins = {-2, -2, 0}, maxs = {2, 2, 0};
	vec3_t start, end;
	trace_t ground;
	float height = origin[2] + self->r.mins[2];
	qboolean haveCenterFloor = qfalse;

	// Full-hull contact on a slope is above the floor under the center. Measure
	// that floor first so the first downhill sample uses the same drop bound as
	// all later samples. If the center is already over the lip but the outer
	// hull is grounded, permit an inward recovery whose next sample is safe.
	const float hullSpan = fmaxf(-self->r.mins[0], self->r.maxs[0]) +
		fmaxf(-self->r.mins[1], self->r.maxs[1]);
	VectorCopy(origin, start);
	start[2] = height + 0.25f;
	VectorCopy(start, end);
	end[2] = height - fmaxf(drop, hullSpan) - 0.25f;
	trap_Trace(&ground, start, mins, maxs, end, self->s.number, mask);
	if (ground.contents & hazards)
		return qfalse;
	if (!ground.startsolid && !ground.allsolid && ground.fraction < 1.0f &&
		ground.plane.normal[2] >= 0.7f && (ground.entityNum == ENTITYNUM_WORLD ||
		(ground.entityNum >= 0 && ground.entityNum < ENTITYNUM_WORLD &&
		!g_entities[ground.entityNum].client))) {
		height = ground.endpos[2];
		haveCenterFloor = qtrue;
	}

	// At most 24 short intervals, plus the initial support trace. Any missing
	// span wider than a normal walking step is tested even when both endpoints
	// are on solid deck. No entity scan or saved per-bot route cache is needed.
	const int steps = (int)ceilf(distance / 8.0f);
	for (int step = 1; step <= steps; ++step) {
		VectorMA(origin, distance * step / steps, dir, start);
		start[2] = height + STEPSIZE + 0.25f;
		VectorCopy(start, end);
		end[2] = height - drop - 0.25f;
		trap_Trace(&ground, start, mins, maxs, end, self->s.number, mask);
		if ((ground.contents & hazards) || (trap_PointContents(start, self->s.number) & hazards))
			return qfalse;
		if (ground.startsolid || ground.allsolid) {
			// A confirmed solid wall stops this command before the unsupported
			// point behind it. Do not mistake every solid-start result for a
			// wall: require the actual standing hull to hit its vertical face.
			vec3_t wallEnd;
			trace_t wall;
			VectorCopy(start, wallEnd);
			wallEnd[2] -= self->r.mins[2];
			G_TraceWalkableSlope(self, origin, wallEnd, mask, &wall);
			return !wall.startsolid && !wall.allsolid && wall.fraction < 1.0f &&
				!(wall.contents & hazards) && fabsf(wall.plane.normal[2]) < 0.7f &&
				(wall.entityNum == ENTITYNUM_WORLD || (wall.entityNum >= 0 &&
				wall.entityNum < ENTITYNUM_WORLD && !g_entities[wall.entityNum].client));
		}
		if (ground.fraction >= 1.0f && !haveCenterFloor) {
			// The actor may start with its center outside a lip while the edge
			// of its standing hull still has support. Permit only the brief
			// supported retreat needed to bring the center back onto the deck.
			// An outward move loses full-hull support or never finds the center
			// floor and is rejected; this cannot bridge a later missing span.
			const float reach = fabsf(dir[0]) * fmaxf(-self->r.mins[0], self->r.maxs[0]) +
				fabsf(dir[1]) * fmaxf(-self->r.mins[1], self->r.maxs[1]);
			if (distance * step / steps > reach + 2.0f)
				return qfalse;
			vec3_t supported, below;
			trace_t edge;
			VectorCopy(start, supported);
			supported[2] = height - self->r.mins[2] + 0.25f;
			VectorCopy(supported, below);
			below[2] -= 2.0f;
			trap_Trace(&edge, supported, self->r.mins, self->r.maxs, below, self->s.number, mask);
			if (edge.startsolid || edge.allsolid || edge.fraction >= 1.0f ||
				edge.plane.normal[2] < 0.7f || (edge.contents & hazards) ||
				(edge.entityNum != ENTITYNUM_WORLD && (edge.entityNum < 0 ||
				edge.entityNum >= ENTITYNUM_WORLD || g_entities[edge.entityNum].client)))
				return qfalse;
			continue;
		}
		if (ground.fraction >= 1.0f || ground.plane.normal[2] < 0.7f ||
			(ground.entityNum != ENTITYNUM_WORLD && (ground.entityNum < 0 ||
			ground.entityNum >= ENTITYNUM_WORLD || g_entities[ground.entityNum].client)) ||
			height - ground.endpos[2] > drop + 0.25f ||
			ground.endpos[2] - height > STEPSIZE + 0.25f)
			return qfalse;
		vec3_t feet;
		VectorCopy(ground.endpos, feet);
		feet[2] += 1.0f;
		if (trap_PointContents(feet, self->s.number) & hazards)
			return qfalse;
		height = ground.endpos[2];
		haveCenterFloor = qtrue;
	}
	return haveCenterFloor;
}

qboolean G_CheckGroundPath(gentity_t *self, const vec3_t direction, float distance, float drop)
{
	if (!self || !self->client) return qfalse;
	return G_CheckGroundPathAt(self, self->client->ps.origin, direction, distance, drop);
}

// Prove a short ordinary world-floor connection without temporary bodies.
// This query uses the complete standing hull at every step. The actual grounded
// endpoint lets a second checked leg start at the correct height on stairs or
// a slope; it is written only after collision and continuous support succeed.
qboolean G_FindGroundPathAt(gentity_t *self, const vec3_t origin, const vec3_t direction,
	float distance, float drop, vec3_t endpoint)
{
	if (!self || !self->client || !endpoint || !(distance >= 0.0f && distance <= 192.0f) ||
		!(drop >= 0.0f))
		return qfalse;
	vec3_t dir = {direction[0], direction[1], 0};
	if (distance == 0.0f) {
		VectorCopy(origin, endpoint);
		return qtrue;
	}
	if (!VectorNormalize(dir) || !G_CheckGroundPathAt(self, origin, dir, distance, drop))
		return qfalse;
	const int mask = (self->clipmask | MASK_SOLID | CONTENTS_BOTCLIP |
		CONTENTS_LAVA | CONTENTS_SLIME) & ~(CONTENTS_BODY | CONTENTS_CORPSE);
	return G_FindCrowdRampStepAt(self, origin, dir, distance, drop, mask, endpoint, NULL);
}

// R192: use the same recognition as physical boarding and departure holds.
// The implementation belongs to ai_util.c with the shared AI controller.
extern qboolean G_AIVerticalLift(const gentity_t *mover);

// A bounded walking connection to/from a live deck. Unlike the static-ground
// planner this admits a solid mover, while retaining continuous hull support and
// checking bodies, botclip and the normal step-height restriction.
qboolean G_AILiftPathClearAt(gentity_t *self, const vec3_t origin, const vec3_t target)
{
	if (!self || !self->client) return qfalse;
	vec3_t direction, current, next, raised, across, below;
	VectorSubtract(target, origin, direction);
	if (!(fabsf(direction[2]) <= STEPSIZE + 1.0f)) return qfalse;
	direction[2] = 0;
	const float distance = VectorNormalize(direction);
	if (!(distance >= 0 && distance <= 192.0f)) return qfalse;
	const int mask = self->clipmask | MASK_SOLID | CONTENTS_BODY | CONTENTS_BOTCLIP |
		CONTENTS_LAVA | CONTENTS_SLIME;
	const int ground = self->client->ps.groundEntityNum;
	qboolean touchedLift = VectorCompare(origin, self->client->ps.origin) &&
		ground >= 0 && ground < ENTITYNUM_WORLD && G_AIVerticalLift(&g_entities[ground]);
	VectorCopy(origin, current);
	const int steps = distance > 0 ? (int)ceilf(distance / 8.0f) : 1;
	for (int step = 1; step <= steps; ++step) {
		trace_t trace;
		VectorMA(origin, distance * step / steps, direction, next);
		next[2] = current[2] + .25f;
		VectorCopy(current, raised); raised[2] += .25f;
		trap_Trace(&trace, current, self->r.mins, self->r.maxs, raised, self->s.number, mask);
		if (trace.startsolid || trace.allsolid || trace.fraction < 1) return qfalse;
		trap_Trace(&trace, raised, self->r.mins, self->r.maxs, next, self->s.number, mask);
		if (trace.startsolid || trace.allsolid) return qfalse;
		if (trace.fraction < 1.0f) {
			// Use Pmove's ordinary step envelope, with the complete hull. The
			// raised path never ignores a body or an overhead obstruction.
			VectorCopy(current, raised); raised[2] += STEPSIZE;
			trap_Trace(&trace, current, self->r.mins, self->r.maxs, raised, self->s.number, mask);
			if (trace.startsolid || trace.allsolid || trace.fraction < 1) return qfalse;
			VectorCopy(next, across); across[2] = raised[2];
			trap_Trace(&trace, raised, self->r.mins, self->r.maxs, across, self->s.number, mask);
			if (trace.startsolid || trace.allsolid || trace.fraction < 1) return qfalse;
			VectorCopy(across, next);
		}
		VectorCopy(next, below); below[2] = current[2] - STEPSIZE * 2 - .25f;
		trap_Trace(&trace, next, self->r.mins, self->r.maxs, below, self->s.number, mask);
		if (trace.startsolid || trace.allsolid || trace.fraction >= 1.0f ||
			trace.plane.normal[2] < .7f ||
			(trace.contents & (CONTENTS_BOTCLIP | CONTENTS_LAVA | CONTENTS_SLIME)) ||
			trace.endpos[2] - current[2] > STEPSIZE + .25f ||
			current[2] - trace.endpos[2] > STEPSIZE * 2 + .25f)
			return qfalse;
		if (trace.entityNum != ENTITYNUM_WORLD) {
			if (trace.entityNum < 0 || trace.entityNum >= ENTITYNUM_WORLD ||
				!G_AIVerticalLift(&g_entities[trace.entityNum])) return qfalse;
			touchedLift = qtrue;
		}
		// Full-hull support is required at every eight-unit step. This admits
		// a narrow landing/deck seam while never crossing an unsupported shaft.
		VectorCopy(trace.endpos, current);
		vec3_t feet;
		VectorCopy(current, feet); feet[2] += self->r.mins[2] + 1;
		if (trap_PointContents(feet, self->s.number) & (CONTENTS_BOTCLIP | CONTENTS_LAVA | CONTENTS_SLIME))
			return qfalse;
	}
	return touchedLift && fabsf(current[2] - target[2]) <= 2.0f;
}

qboolean G_AILiftPathClear(gentity_t *self, const vec3_t target)
{
	return self && self->client && G_AILiftPathClearAt(self, self->client->ps.origin, target);
}

// The authored waypoint centre may be occupied, at the other stop, or outside
// the present deck. Choose one of ten inset deck positions, nearest first;
// every result must carry this actor's whole hull and a live path to that spot.
qboolean G_AILiftBoardingPoint(gentity_t *self, gentity_t *mover, vec3_t target)
{
	if (!self || !self->client || !G_AIVerticalLift(mover)) return qfalse;
	const float z = self->client->ps.origin[2];
	const float marginX = fminf(12, fmaxf(2, (mover->r.absmax[0] - mover->r.absmin[0] -
		(self->r.maxs[0] - self->r.mins[0])) * .25f));
	const float marginY = fminf(12, fmaxf(2, (mover->r.absmax[1] - mover->r.absmin[1] -
		(self->r.maxs[1] - self->r.mins[1])) * .25f));
	const float left = mover->r.absmin[0] - self->r.mins[0] + marginX;
	const float right = mover->r.absmax[0] - self->r.maxs[0] - marginX;
	const float bottom = mover->r.absmin[1] - self->r.mins[1] + marginY;
	const float top = mover->r.absmax[1] - self->r.maxs[1] - marginY;
	if (left > right || bottom > top) return qfalse;
	vec3_t candidates[10];
	VectorSet(candidates[0], Com_Clamp(left, right, self->client->ps.origin[0]),
		Com_Clamp(bottom, top, self->client->ps.origin[1]), z);
	for (int i = 0; i < 9; ++i)
		VectorSet(candidates[i + 1], left + (right-left) * (i % 3) * .5f,
			bottom + (top-bottom) * (i / 3) * .5f, z);
	unsigned int tried = 0;
	for (int attempt = 0; attempt < 10; ++attempt) {
		int best = -1;
		float bestDistance = 192.0f * 192.0f;
		for (int i = 0; i < 10; ++i) {
			if (tried & (1U << i)) continue;
			const float distance = DistanceSquared(self->client->ps.origin, candidates[i]);
			if (distance <= bestDistance) { bestDistance = distance; best = i; }
		}
		if (best < 0) break;
		tried |= 1U << best;
		vec3_t above, below;
		trace_t floor;
		VectorCopy(candidates[best], above); above[2] = z + self->r.mins[2] + STEPSIZE + .5f;
		VectorCopy(above, below); below[2] = z + self->r.mins[2] - STEPSIZE * 2;
		trap_Trace(&floor, above, NULL, NULL, below, self->s.number, MASK_SOLID | CONTENTS_BOTCLIP);
		if (floor.startsolid || floor.allsolid || floor.fraction >= 1 ||
			floor.entityNum != mover->s.number || floor.plane.normal[2] < .7f ||
			(floor.contents & CONTENTS_BOTCLIP))
			continue;
		candidates[best][2] = floor.endpos[2] - self->r.mins[2] + .5f;
		if (!G_AILiftPathClear(self, candidates[best])) continue;
		VectorCopy(candidates[best], target);
		return qtrue;
	}
	return qfalse;
}

// Temporary local steering is shared by client bots and NPC navigation. It
// never changes their destination or combat input. The cache keeps a verified
// detour long enough to get around a shoulder instead of returning to the same
// blocked line after one command. Actors without movement only answer a short
// request to clear the way; they do not acquire a new goal here.
extern qboolean PM_InKnockDown(playerState_t *ps);

typedef struct {
	gclient_t *client;
	gNPC_t *npc;
	int sampleTime, nextProbe, holdUntil, requestUntil;
	int detourStarted, retryAfter, spawnCount, requestPriority;
	int flowCheck, flowWaitStarted, requestStarted, requestCooldown;
	// Private server state; pooled NPC slots require their entity serial
	// as well as the client spawn count to identify an incarnation.
	int mergeOwner, mergeSpawn, generation, mergeGeneration;
	// A returned decision has a different lifetime/origin from its probe.
	int decisionTime;
	vec3_t decisionOrigin;
	qboolean flowBusy;
	float passageWidth, passageBestDistance;
	int passageProgressTime;
	int kind, blocker, blockedSince, waitStarted, idleDiagonalRetryAfter;
    // NPC-only physical progress observation; per-incarnation live state.
    int npcMotionAt, npcStillSince;
    vec3_t npcMotionOrigin;
    /* R26: observation follows actual Pmove origin, not changing goals or
     * a single zero command returned by collision avoidance. */
    int recoveryIntentAt, recoverySampleAt, recoverySince, recoveryNextTry;
    int recoveryUntil, recoveryAttempt, recoveryJamAt;
    vec3_t recoveryIntent, recoveryAnchor, recoveryJam, recoveryStart, recoveryDir, recoveryFan;
    float recoveryDistance;
	// Bounded private physical route; the AI's authored goal remains separate.
	int groundCount, groundIndex, groundUntil, groundCommandTime, groundRetryAfter, groundMask;
    int groundDuck, groundStandHeight, groundCrouchHeight, groundProofWaitAt, groundBraked, groundRecheck, groundHolding, groundRepairUntil;
    int groundOscStarted, groundOscReturned, groundBodyTime;
    gentity_t *groundNpcGoal;
	int groundStillSince, groundMoveTime, groundSampleTime;
	int groundHintSerial, groundHintIndex, groundHintPoint, groundHintSeed;
	int groundProgressTime, groundJoinUntil, groundCheckAt, groundExactFirst, groundDirectCheck, groundSearchActive;
	float groundBestDistance, groundMoveCap, groundOscBestDistance, groundOscMaxDistance;
	vec3_t groundPath[16], groundGoal, groundStillOrigin, groundObservedGoal, groundMoveOrigin;
    vec3_t groundMins, groundMaxs, groundIntent, groundOscOrigin, groundOscAway;
	vec3_t groundSegmentOrigin, groundVerifiedOrigin, groundCommandOrigin, groundCommand;
	vec3_t direction, desired, goal, origin, requestFlow, requestOrigin;
} crowdAvoid_t;
static crowdAvoid_t crowdAvoid[MAX_GENTITIES];
static int crowdAvoidMapTime, crowdAvoidLastTime;

enum { CROWD_NONE, CROWD_WALL, CROWD_SIDE, CROWD_YIELD, CROWD_WAIT, CROWD_RETREAT };

qboolean G_CrowdWalker(const gentity_t *self)
{
	if (!self || !self->client || !self->inuse || self->health <= 0 ||
		(!self->NPC && !(self->r.svFlags & SVF_BOT)) ||
		!(self->r.contents & CONTENTS_BODY) || !(self->clipmask & CONTENTS_BODY))
		return qfalse;
	playerState_t *ps = &self->client->ps;
	if (ps->pm_type != PM_NORMAL || ps->groundEntityNum == ENTITYNUM_NONE || ps->gravity <= 0 ||
		(ps->userInt1 & LOCK_ALL_MASK) || ps->forceHandExtend != HANDEXTEND_NONE ||
		ps->saberLockTime > level.time || PM_InKnockDown(ps) || BG_InRoll(ps, ps->legsAnim) ||
		self->m_pVehicle || ps->m_iVehicleNum || self->client->noclip || self->waterlevel > 1 ||
		(ps->pm_flags & (PMF_STUCK_TO_WALL | PMF_GRAPPLE_PULL)) ||
		(ps->eFlags2 & (EF2_FLYING | EF2_HELD_BY_MONSTER)) || ps->heldByClient ||
		ps->forceGripChangeMovetype || (self->r.svFlags & SVF_ICARUS_FREEZE) ||
		self->next_roff_time > level.time || self->client->jetPackOn ||
		(ps->eFlags & (EF_JETPACK_ACTIVE | EF_JETPACK_FLAMING)))
		return qfalse;
	if (ps->groundEntityNum >= 0 && ps->groundEntityNum < ENTITYNUM_WORLD &&
		(g_entities[ps->groundEntityNum].client || g_entities[ps->groundEntityNum].s.eType == ET_MOVER))
		return qfalse;
	return !self->NPC || (self->NPC->behaviorState != BS_CINEMATIC &&
		self->NPC->tempBehavior != BS_CINEMATIC && !(self->NPC->scriptFlags & SCF_FORCED_MARCH) &&
		!(self->NPC->aiFlags & NPCAI_CUSTOM_GRAVITY) && self->NPC->jumpState == JS_WAITING);
}

static crowdAvoid_t *G_CrowdState(gentity_t *self)
{
	if (crowdAvoidMapTime != level.startTime || level.time < crowdAvoidLastTime) {
		memset(crowdAvoid, 0, sizeof(crowdAvoid));
		crowdAvoidMapTime = level.startTime;
	}
	crowdAvoidLastTime = level.time;
	crowdAvoid_t *state = &crowdAvoid[self->s.number];
	if (state->client != self->client || state->npc != self->NPC ||
		state->generation != self->s.userInt2 ||
		state->spawnCount != self->client->ps.persistant[PERS_SPAWN_COUNT] ||
		state->sampleTime > level.time || (state->sampleTime &&
		DistanceSquared(state->origin, self->client->ps.origin) > 256.0f * 256.0f)) {
		memset(state, 0, sizeof(*state));
		state->client = self->client;
		state->npc = self->NPC;
		state->generation = self->s.userInt2;
		state->spawnCount = self->client->ps.persistant[PERS_SPAWN_COUNT];
		VectorCopy(self->client->ps.origin, state->origin);
	}
	return state;
}

// An NPC may continue reporting NAV_MoveToGoal while physically jammed.
// This fixed-rate, private sample distinguishes an advancing NPC file from a
// stationary one without altering waypoint goals or scripted movement.
static qboolean G_CrowdNPCPhysicallyStalled(gentity_t *self, crowdAvoid_t *state)
{
    if (!self->NPC) return qfalse;
    if (!state->npcMotionAt || state->npcMotionAt > level.time) {
        state->npcMotionAt = state->npcStillSince = level.time ? level.time : 1;
        VectorCopy(self->client->ps.origin, state->npcMotionOrigin);
        return qfalse;
    }
    if (level.time - state->npcMotionAt >= 250) {
        vec3_t delta;
        VectorSubtract(self->client->ps.origin, state->npcMotionOrigin, delta);
        if (delta[0]*delta[0]+delta[1]*delta[1] >= 100 || fabsf(delta[2]) > 24)
            state->npcStillSince = level.time;
        state->npcMotionAt = level.time;
        VectorCopy(self->client->ps.origin, state->npcMotionOrigin);
    }
    return level.time - state->npcStillSince >= 1500;
}

// A same-face merge has one winning actor. Propagated requests keep
// that owner, reject requests to the winner itself, and do not create
// a claim for an owner that is already yielding to another actor.
static void G_CrowdRequestYieldFor(gentity_t *blocker, const vec3_t flow, int priority, const vec3_t origin, gentity_t *owner)
{
	if (!G_CrowdWalker(blocker) || blocker->s.number < 0 || blocker->s.number >= MAX_GENTITIES || blocker == owner)
		return;
	crowdAvoid_t *state = G_CrowdState(blocker);
	if (owner) {
		if (!G_CrowdWalker(owner)) return;
		crowdAvoid_t *claim = G_CrowdState(owner);
		if (claim->mergeOwner || claim->requestUntil > level.time ||
			(claim->requestPriority > 1 && claim->flowWaitStarted)) return;
	}
	if (state->requestCooldown > level.time) return;
	if (state->requestStarted && level.time - state->requestStarted >= 20000) {
		state->requestUntil = state->requestPriority = state->requestStarted = state->mergeOwner = 0;
		state->flowWaitStarted = 0;
		state->kind = CROWD_NONE;
		state->requestCooldown = level.time + 1500;
		return;
	}
	// Keep an accepted clearance request stable while its queue catches up.
	const int ownerNumber = owner ? owner->s.number + 1 : 0;
	const qboolean earlierMerge = ownerNumber && state->mergeOwner && ownerNumber < state->mergeOwner &&
		priority >= state->requestPriority;
	if (state->requestUntil <= level.time || priority > state->requestPriority || earlierMerge) {
		const qboolean newFlow = !state->requestStarted || priority > state->requestPriority ||
			state->mergeOwner != ownerNumber || DotProduct(state->requestFlow, flow) <= 0.5f;
		if (newFlow) {
			state->mergeOwner = ownerNumber;
			state->mergeGeneration = owner ? owner->s.userInt2 : 0;
			state->mergeSpawn = owner ? owner->client->ps.persistant[PERS_SPAWN_COUNT] : 0;
			VectorCopy(flow, state->requestFlow);
			VectorCopy(origin, state->requestOrigin);
			state->flowWaitStarted = 0;
			state->flowCheck = 0;
			// Changing owner, heading, or priority cannot renew this epoch.
			if (!state->requestStarted) state->requestStarted = level.time;
		}
		state->requestPriority = priority;
		state->requestUntil = level.time + 650;
		state->nextProbe = 0;
	} else if (DotProduct(state->requestFlow, flow) > 0.5f) {
		// Extending the same request must not restart its probe on every
		// follower's update or rotate a clearance move midway through it.
		state->requestUntil = level.time + 650;
	}
}

void G_CrowdRequestYield(gentity_t *blocker, const vec3_t flow, int priority, const vec3_t origin)
{
	G_CrowdRequestYieldFor(blocker, flow, priority, origin, NULL);
}

// Release a merge when its winner clears the throat, moves away, loses
// movement ownership, or is replaced. The receiver backs along flow;
// the winner makes forward progress in the opposite direction.
static qboolean G_CrowdMergeBusy(const crowdAvoid_t *state)
{
	const int num = state->mergeOwner - 1;
	if (num < 0 || num >= ENTITYNUM_WORLD) return qfalse;
	gentity_t *owner = &g_entities[num];
	if (!G_CrowdWalker(owner) || owner->s.userInt2 != state->mergeGeneration ||
		owner->client->ps.persistant[PERS_SPAWN_COUNT] != state->mergeSpawn)
		return qfalse;
	crowdAvoid_t *claim = G_CrowdState(owner);
	if (claim->mergeOwner || claim->requestUntil > level.time ||
		(claim->requestPriority > 1 && claim->flowWaitStarted)) return qfalse;
	vec3_t offset;
	VectorSubtract(owner->client->ps.origin, state->requestOrigin, offset);
	if (fabsf(offset[2]) > 128 || VectorLengthSquared(offset) > 256 * 256) return qfalse;
	offset[2] = 0;
	const float retreat = DotProduct(offset, state->requestFlow);
	VectorMA(offset, -retreat, state->requestFlow, offset);
	return retreat > -64 && VectorLengthSquared(offset) < 96 * 96;
}

static qboolean G_CrowdProbe(gentity_t *self, const vec3_t direction, float reach, trace_t *trace)
{
	vec3_t end;
	VectorMA(self->client->ps.origin, reach, direction, end);
	G_TraceWalkableSlope(self, self->client->ps.origin, end,
		self->clipmask | CONTENTS_BODY | CONTENTS_BOTCLIP, trace);
	qboolean clear = !trace->startsolid && !trace->allsolid && trace->fraction >= 1.0f;
	// Retain Pmove's ordinary low-step/ramp allowance. Bodies and movers are
	// never made passable by raising the feet of a clearance trace.
	if (!clear && trace->entityNum == ENTITYNUM_WORLD &&
		!(trace->contents & CONTENTS_BOTCLIP)) {
		trace_t obstruction;
		clear = G_FindCrowdStepWithTrace(self, direction, reach, STEPSIZE * 2, &obstruction);
		// A walkable stair can hide the actual actor blocking the next tread.
		// Keep that body's identity instead of treating it as the first riser.
		if (!clear && obstruction.entityNum >= 0 && obstruction.entityNum < ENTITYNUM_WORLD &&
			g_entities[obstruction.entityNum].client)
			*trace = obstruction;
	}
	// A real recent body obstruction distinguishes a congested physical
	// shuffle from a solitary actor's legitimate wall-route reconsideration.
	// Observe the existing resolved trace only; no extra scan or query.
	if (!clear && self->s.number >= 0 && self->s.number < MAX_GENTITIES &&
		self == &g_entities[self->s.number] && trace->entityNum >= 0 &&
		trace->entityNum < ENTITYNUM_WORLD) {
		const gentity_t *body = &g_entities[trace->entityNum];
		if (body != self && body->client && body->inuse && body->r.linked &&
			body->health > 0 && (body->r.contents & CONTENTS_BODY))
			G_CrowdState(self)->groundBodyTime = level.time;
	}
	// Candidate clearance and stopping support have different horizons. A
	// short sidestep must not be accepted only to have the final ledge guard
	// cancel it forever because momentum would carry it beyond the bridge.
	const playerState_t *ps = &self->client->ps;
	const float dt = fminf(0.2f, fmaxf(0.001f, (level.time - ps->commandTime) * 0.001f));
	const float speed = fmaxf(ps->speed, sqrtf(ps->velocity[0] * ps->velocity[0] + ps->velocity[1] * ps->velocity[1]));
	const float supportReach = fminf(192, fmaxf(reach, speed * (dt + 1.0f / 6.0f) + 12));
	return clear && G_CheckGroundPath(self, direction, supportReach, STEPSIZE * 2);
}

// Short counterflow clearance also applies to a crowded open room. Only
// static geometry or missing floor can justify holding the cleared lane for
// the rest of a single-file column. Temporary bodies do not prove that case.
static qboolean G_CrowdNarrow(gentity_t *self, const vec3_t travel, vec3_t flow)
{
	trace_t walls[2];
	VectorCopy(travel, flow);
	vec3_t side = {travel[1], -travel[0], 0};
	const float half = fabsf(side[0]) * fmaxf(-self->r.mins[0], self->r.maxs[0]) +
		fabsf(side[1]) * fmaxf(-self->r.mins[1], self->r.maxs[1]);
	for (int sign = 0; sign < 2; ++sign) {
		vec3_t end;
		trace_t world;
		// Two opposite streams can each move half a hull width. Check the
		// standing hull there and require floor under its outer shoulder.
		VectorMA(self->client->ps.origin, half + 2.5f, side, end);
		G_TraceWalkableSlope(self, self->client->ps.origin, end,
			(self->clipmask | CONTENTS_BOTCLIP) & ~CONTENTS_BODY, &world);
		if (!world.startsolid && !world.allsolid && world.fraction >= 1.0f &&
			G_CheckGroundPath(self, side, 2 * half + 4, STEPSIZE * 2))
			return qfalse;
		walls[sign] = world;
		VectorScale(side, -1, side);
	}
	// Two opposed static faces prove the corridor axis. A slightly
	// diagonal retreat otherwise steers the whole column into a wall.
	// Reuse these probes; one wall or an open room cannot supply an axis.
	if (walls[0].entityNum == ENTITYNUM_WORLD && walls[1].entityNum == ENTITYNUM_WORLD &&
		!walls[0].startsolid && !walls[1].startsolid && !walls[0].allsolid && !walls[1].allsolid &&
		walls[0].fraction < 1 && walls[1].fraction < 1 &&
		fabsf(walls[0].plane.normal[2]) < .05f && fabsf(walls[1].plane.normal[2]) < .05f &&
		DotProduct(walls[0].plane.normal, walls[1].plane.normal) < -.98f) {
		vec3_t axis = {walls[0].plane.normal[1], -walls[0].plane.normal[0], 0};
		if (DotProduct(axis, travel) < 0) VectorScale(axis, -1, axis);
		if (VectorNormalize(axis) > 0 && DotProduct(axis, travel) > .5f)
			VectorCopy(axis, flow);
	}
	return qtrue;
}

static qboolean G_CrowdRemember(gentity_t *self, crowdAvoid_t *state, const vec3_t direction,
	int kind, vec3_t out)
{
	// Let the existing movement slide/recovery resolve a stalled body queue.
	// A cached stop is temporary; it must not suppress native input forever.
	if (kind == CROWD_WAIT && state->requestPriority < 2) {
		if (state->kind != CROWD_WAIT) state->waitStarted = level.time;
		else if (level.time - state->waitStarted >= 1500) {
			state->kind = CROWD_NONE;
			state->waitStarted = 0;
			state->retryAfter = level.time + 3000;
			return qfalse;
		}
	} else state->waitStarted = 0;
	VectorCopy(direction, state->direction);
	VectorCopy(direction, out);
	if ((kind == CROWD_WALL || kind == CROWD_RETREAT) &&
		state->kind != CROWD_WALL && state->kind != CROWD_RETREAT)
		state->detourStarted = level.time;
	state->kind = kind;
	state->holdUntil = level.time + ((kind == CROWD_WALL || kind == CROWD_RETREAT) ? 900 : 450);
	state->sampleTime = level.time;
	state->nextProbe = level.time + 125 + (self->s.number * 13 & 63);
	VectorCopy(self->client->ps.origin, state->origin);
	state->decisionTime = level.time;
	VectorCopy(self->client->ps.origin, state->decisionOrigin);
	return qtrue;
}

// Bound the extra idle clearance work independently of normal avoidance.
// A rotating entity cursor gives later slots a turn; a bounded idle wrap
// without scanning actors or retaining a movement/request owner.
static int crowdIdleDiagonalMapTime, crowdIdleDiagonalTime;
static int crowdIdleDiagonalUsed, crowdIdleDiagonalCursor, crowdIdleDiagonalGranted;
static qboolean G_CrowdIdleDiagonalBudget(gentity_t *self, crowdAvoid_t *state)
{
    if (crowdIdleDiagonalMapTime != level.startTime || level.time < crowdIdleDiagonalTime) {
        crowdIdleDiagonalMapTime = level.startTime;
        crowdIdleDiagonalTime = level.time;
        crowdIdleDiagonalUsed = crowdIdleDiagonalCursor = 0;
        crowdIdleDiagonalGranted = level.time;
    }
    if (crowdIdleDiagonalTime != level.time) {
        crowdIdleDiagonalUsed = 0;
        crowdIdleDiagonalTime = level.time;
    }
    if (level.time - crowdIdleDiagonalGranted >= 500) crowdIdleDiagonalCursor = 0;
    if (state->idleDiagonalRetryAfter > level.time ||
        self->s.number < crowdIdleDiagonalCursor || crowdIdleDiagonalUsed >= 16)
        return qfalse;
    // Reserve both candidates even when the first one succeeds.
    crowdIdleDiagonalUsed += 2;
    crowdIdleDiagonalCursor = self->s.number + 1;
    crowdIdleDiagonalGranted = level.time;
    return qtrue;
}

static qboolean G_CrowdYield(gentity_t *self, crowdAvoid_t *state, vec3_t out)
{
	// Once clear, hold beside the winner instead of drifting farther out.
	// A fresh physical blocker request still lets a rear receiver move
	// enough to clear the actor behind it in the same back-out chain.
	if (state->mergeOwner && state->requestUntil <= level.time) {
		vec3_t offset;
		VectorSubtract(self->client->ps.origin, state->requestOrigin, offset);
		VectorMA(offset, -DotProduct(offset, state->requestFlow), state->requestFlow, offset);
		offset[2] = 0;
		if (VectorLengthSquared(offset) >= 44 * 44)
			return G_CrowdRemember(self, state, vec3_origin, CROWD_YIELD, out);
	}
	vec3_t side = {state->requestFlow[1], -state->requestFlow[0], 0};
	trace_t trace;
	// Clear a shoulder where space exists. In a one-person corridor, move
	// with the requested flow until a shoulder becomes available at its end.
	if (G_CrowdProbe(self, side, 38, &trace))
		return G_CrowdRemember(self, state, side, CROWD_YIELD, out);
	if (G_CrowdProbe(self, state->requestFlow, 16, &trace))
		return G_CrowdRemember(self, state, state->requestFlow, CROWD_YIELD, out);
	if (trace.entityNum >= 0 && trace.entityNum < ENTITYNUM_WORLD &&
		g_entities[trace.entityNum].client)
		G_CrowdRequestYieldFor(&g_entities[trace.entityNum], state->requestFlow, state->requestPriority, state->requestOrigin,
			state->mergeOwner ? &g_entities[state->mergeOwner - 1] : NULL);
	VectorScale(side, -1, side);
	if (G_CrowdProbe(self, side, 38, &trace))
		return G_CrowdRemember(self, state, side, CROWD_YIELD, out);
    // A parked actor may have a supported diagonal shoulder even when the
    // three cardinal clearance choices fail. Reserved passage/merge flows
    // keep their original steering and request epoch unchanged.
    if (state->requestPriority == 0 && !state->mergeOwner &&
        state->requestUntil > level.time && VectorLengthSquared(state->desired) < .001f &&
        self->client->passUntil <= level.time && self->client->passUsedUntil <= level.time &&
        (!self->NPC || !trap_ICARUS_TaskIDPending(self, TID_MOVE_NAV)) &&
        G_CrowdIdleDiagonalBudget(self, state)) {
        vec3_t diagonal;
        // side is now the opposite shoulder; prefer flow plus the first one.
        VectorSubtract(state->requestFlow, side, diagonal);
        if (VectorNormalize(diagonal) && G_CrowdProbe(self, diagonal, 38, &trace))
            return G_CrowdRemember(self, state, diagonal, CROWD_YIELD, out);
        VectorAdd(state->requestFlow, side, diagonal);
        if (VectorNormalize(diagonal) && G_CrowdProbe(self, diagonal, 38, &trace))
            return G_CrowdRemember(self, state, diagonal, CROWD_YIELD, out);
        state->idleDiagonalRetryAfter = level.time + 1000 + (self->s.number * 17 & 127);
    }
	if (!G_CheckGroundPath(self, state->requestFlow, 38, STEPSIZE * 2)) {
		// A clearance request can be impossible at the side of a bridge.
		// Let the receiver's own route find its entrance instead of having
		// followers refresh an unsafe request forever.
		state->requestUntil = state->mergeOwner = 0;
		state->kind = CROWD_NONE;
		state->nextProbe = 0;
		return qfalse;
	}
	return G_CrowdRemember(self, state, vec3_origin, CROWD_YIELD, out);
}

// After backing out of a single-file conflict, wait off the lane for its
// current column to pass. Otherwise the yielding actor immediately re-enters
// and meets the same head-on obstruction again. The engine broadphase limits
// this query to the nearby lane; the bounded list is two KiB, not MAX_GENTITIES.
static qboolean G_CrowdFlowBusy(gentity_t *self, crowdAvoid_t *state)
{
	vec3_t relative, center, end, mins, maxs;
	VectorSubtract(self->client->ps.origin, state->requestOrigin, relative);
	VectorMA(state->requestOrigin, DotProduct(relative, state->requestFlow), state->requestFlow, center);
	VectorMA(center, -512, state->requestFlow, end);
	for (int k = 0; k < 2; ++k) {
		mins[k] = fminf(center[k], end[k]) - 64;
		maxs[k] = fmaxf(center[k], end[k]) + 64;
	}
	mins[2] = fminf(self->client->ps.origin[2], state->requestOrigin[2]) - 128;
	maxs[2] = fmaxf(self->client->ps.origin[2], state->requestOrigin[2]) + 128;
	int nearby[512];
	int count = trap_EntitiesInBox(mins, maxs, nearby, 512);
	for (int i = 0; i < count; ++i) {
		int num = nearby[i];
		if (num < 0 || num >= ENTITYNUM_WORLD || num == self->s.number)
			continue;
		gentity_t *other = &g_entities[num];
		if (!other->inuse || !other->client || other->health <= 0 || other->client->ps.pm_type != PM_NORMAL)
			continue;
		vec3_t offset, heading;
		VectorSubtract(other->client->ps.origin, center, offset);
		offset[2] = 0;
		const float along = DotProduct(offset, state->requestFlow);
		VectorMA(offset, -along, state->requestFlow, offset);
		if (along < -512 || along > 32 || VectorLengthSquared(offset) > 56 * 56)
			continue;
		crowdAvoid_t *flow = &crowdAvoid[num];
		const qboolean valid = flow->client == other->client && flow->npc == other->NPC &&
			flow->spawnCount == other->client->ps.persistant[PERS_SPAWN_COUNT] &&
			flow->generation == other->s.userInt2 &&
			flow->sampleTime <= level.time && flow->requestStarted <= level.time &&
			DistanceSquared(flow->origin, other->client->ps.origin) <= 256 * 256;
		// Actors backing out of this reserved column are not admitted
		// traffic. Counting their requested heading makes the yielding
		// column hold itself busy after the actual oncoming file passes.
		if (valid && flow->requestPriority > 1 && flow->requestStarted &&
			level.time - flow->requestStarted < 20000 &&
			DotProduct(flow->requestFlow, state->requestFlow) > .5f)
			continue;
		if (valid && flow->requestUntil > level.time)
			VectorCopy(flow->requestFlow, heading);
		else if (valid && flow->sampleTime > level.time - 500)
			VectorCopy(flow->desired, heading);
		else if (other->NPC)
			VectorCopy(other->client->ps.moveDir, heading);
		else
			VectorCopy(other->client->ps.velocity, heading);
		heading[2] = 0;
		if (VectorNormalize(heading) > 0 && DotProduct(heading, state->requestFlow) > 0.5f)
			return qtrue;
	}
	// Missiles and other linked objects can fill the query too. A truncated
	// result is not proof of an empty lane; the finite hold below still expires.
	return count == 512;
}

// Only stopped shoulders converging on the same nearby static face
// compete for this merge. Rear rows, unrelated corners, and walkable
// stair risers must not take ownership of the front pair's clearance.
static qboolean G_CrowdMergeFace(gentity_t *self, gentity_t *blocker,
	crowdAvoid_t *state, crowdAvoid_t *other, vec3_t flow)
{
	if (level.time - state->blockedSince < 500 || !G_CrowdWalker(blocker) ||
		VectorLengthSquared(self->client->ps.velocity) >= 25 ||
		VectorLengthSquared(blocker->client->ps.velocity) >= 25 ||
		other->sampleTime < level.time - 3500 ||
		VectorLengthSquared(other->desired) < .001f)
		return qfalse;
	gentity_t *actors[2] = {self, blocker};
	const float *goals[2] = {state->goal, other->goal};
	vec3_t toward[2];
	trace_t world[2];
	float reach[2], face[2];
	for (int i = 0; i < 2; ++i) {
		gentity_t *actor = actors[i];
		VectorSubtract(goals[i], actor->client->ps.origin, toward[i]);
		toward[i][2] = 0;
		reach[i] = fminf(38, VectorNormalize(toward[i]));
		if (reach[i] < 1) return qfalse;
		vec3_t end;
		VectorMA(actor->client->ps.origin, reach[i], toward[i], end);
		trap_Trace(&world[i], actor->client->ps.origin, actor->r.mins, actor->r.maxs,
			end, actor->s.number, (actor->clipmask | MASK_SOLID | CONTENTS_BOTCLIP) &
			~(CONTENTS_BODY | CONTENTS_CORPSE));
		if (world[i].startsolid || world[i].allsolid || world[i].fraction >= 1 ||
			world[i].entityNum != ENTITYNUM_WORLD || fabsf(world[i].plane.normal[2]) > .05f ||
			world[i].fraction * reach[i] > 8)
			return qfalse;
		const float *normal = world[i].plane.normal;
		const float support = fabsf(normal[0]) * fmaxf(-actor->r.mins[0], actor->r.maxs[0]) +
			fabsf(normal[1]) * fmaxf(-actor->r.mins[1], actor->r.maxs[1]);
		face[i] = DotProduct(world[i].endpos, normal) - support;
	}
	if (DotProduct(world[0].plane.normal, world[1].plane.normal) < .98f ||
		fabsf(face[0] - face[1]) > 8) return qfalse;
	VectorScale(world[0].plane.normal, -1, flow);
	flow[2] = 0;
	VectorNormalize(flow);
	vec3_t side = {flow[1], -flow[0], 0}, offset;
	VectorSubtract(blocker->client->ps.origin, self->client->ps.origin, offset);
	const float along = DotProduct(offset, flow), across = fabsf(DotProduct(offset, side));
	const float half = fabsf(side[0]) * fmaxf(-self->r.mins[0], self->r.maxs[0]) +
		fabsf(side[1]) * fmaxf(-self->r.mins[1], self->r.maxs[1]);
	const float otherHalf = fabsf(side[0]) * fmaxf(-blocker->r.mins[0], blocker->r.maxs[0]) +
		fabsf(side[1]) * fmaxf(-blocker->r.mins[1], blocker->r.maxs[1]);
	if (fabsf(along) > 8 || across <= half || across > half + otherHalf + 8 ||
		DotProduct(toward[0], flow) <= 0 || DotProduct(toward[1], flow) <= 0 ||
		DotProduct(toward[0], side) * DotProduct(toward[1], side) >= 0)
		return qfalse;
	vec3_t endpoint;
	return !G_FindGroundPathAt(self, self->client->ps.origin, toward[0], reach[0], STEPSIZE * 2, endpoint);
}

// A reversal must open a supported continuation beyond the proposed stride.
// Merely pointing closer to a goal behind a pillar does not prove a doorway.
static qboolean G_CrowdOpensGoal(gentity_t *self, const vec3_t direction,
	float distance, const vec3_t goal)
{
	vec3_t end, onward, continuation;
	if (!G_FindGroundPathAt(self, self->client->ps.origin, direction,
		distance, STEPSIZE * 2, end)) return qfalse;
	VectorSubtract(goal, end, onward);
	onward[2] = 0;
	const float remaining = VectorNormalize(onward);
	return remaining < 1 || G_FindGroundPathAt(self, end, onward,
		fminf(remaining, 192), STEPSIZE * 2, continuation);
}

static qboolean G_CrowdAvoidMoveNative(gentity_t *self, const vec3_t desired, const vec3_t goal, vec3_t out)
{
	if (!G_CrowdWalker(self) || self->s.number < 0 || self->s.number >= MAX_GENTITIES)
		return qfalse;
	crowdAvoid_t *state = G_CrowdState(self);
	if (state->requestStarted && level.time - state->requestStarted >= 20000) {
		state->requestUntil = state->requestPriority = state->requestStarted = state->mergeOwner = 0;
		state->flowWaitStarted = 0;
		state->kind = CROWD_NONE;
		state->requestCooldown = level.time + 1500;
	}
	if (state->mergeOwner) {
		if (!G_CrowdMergeBusy(state)) {
			state->requestUntil = state->requestPriority = state->requestStarted = state->mergeOwner = 0;
			state->kind = CROWD_NONE;
			state->nextProbe = 0;
		}
	}
	if (state->requestPriority == 1 && state->requestUntil <= level.time && !state->mergeOwner) {
		state->requestPriority = state->requestStarted = 0;
		state->flowWaitStarted = 0;
	}
	// Passage steering and final input may query the same actor twice.
	// Reuse the first accepted decision only at this exact position/time;
	// do not reinterpret its output as a new route intention. A new accepted
	// clearance request resets nextProbe and therefore overrides this result.
	if (state->decisionTime == level.time && state->kind &&
		DistanceSquared(state->decisionOrigin, self->client->ps.origin) < .0001f &&
		state->nextProbe > level.time && state->holdUntil > level.time) {
		VectorCopy(state->direction, out);
		return qtrue;
	}
	vec3_t travel = {desired[0], desired[1], 0};
	const qboolean moving = VectorNormalize(travel) > 0.0f;
	const float cacheTravel = self->NPC ? 12.0f : 28.0f;
	if (DistanceSquared(goal, state->goal) > 64.0f * 64.0f && state->requestUntil <= level.time && !state->mergeOwner) {
		state->kind = CROWD_NONE;
		state->nextProbe = 0;
	}
	if (DistanceSquared(self->client->ps.origin, state->origin) > cacheTravel * cacheTravel ||
		(state->kind == CROWD_NONE && moving && DotProduct(travel, state->desired) < 0.98f))
		state->nextProbe = 0;
	if (!moving) {
		// Freshly parked/camping actors must not retain an old moving heading
		// forever: followers need to distinguish them from a flowing queue.
		VectorClear(state->desired);
		state->sampleTime = level.time;
		VectorCopy(self->client->ps.origin, state->origin);
		if (state->requestUntil <= level.time && !state->mergeOwner) return qfalse;
	}
	if (state->retryAfter > level.time && state->requestUntil <= level.time && !state->mergeOwner)
		return qfalse;
	if (state->nextProbe > level.time) {
		if (state->holdUntil > level.time && state->kind) {
			state->decisionTime = level.time;
			VectorCopy(self->client->ps.origin, state->decisionOrigin);
			VectorCopy(state->direction, out);
			return qtrue;
		}
		return qfalse;
	}
	state->sampleTime = level.time;
	state->nextProbe = level.time + 125 + (self->s.number * 13 & 63);
	VectorCopy(self->client->ps.origin, state->origin);
	VectorCopy(travel, state->desired);
	VectorCopy(goal, state->goal);
	if (state->requestUntil > level.time || state->mergeOwner)
		return G_CrowdYield(self, state, out);
	if (moving && state->requestPriority > 1 && DotProduct(travel, state->requestFlow) < -0.5f) {
		if (!state->flowWaitStarted) state->flowWaitStarted = level.time;
		if (state->flowCheck <= level.time) {
			state->flowBusy = G_CrowdFlowBusy(self, state);
			state->flowCheck = level.time + 250 + (self->s.number & 31);
		}
		if (state->flowBusy && level.time - state->flowWaitStarted < 20000) {
			vec3_t offset;
			VectorSubtract(self->client->ps.origin, state->requestOrigin, offset);
			VectorMA(offset, -DotProduct(offset, state->requestFlow), state->requestFlow, offset);
			offset[2] = 0;
			if (VectorLengthSquared(offset) < 44 * 44) {
				state->requestUntil = level.time + 300;
				return G_CrowdYield(self, state, out);
			}
			return G_CrowdRemember(self, state, vec3_origin, CROWD_WAIT, out);
		}
		state->requestPriority = 0;
		state->flowWaitStarted = 0;
		state->requestStarted = 0;
	}
	if (!moving) {
		state->kind = CROWD_NONE;
		return qfalse;
	}

	const float reach = Com_Clamp(38, 64, self->r.maxs[0] * 2 + self->client->ps.speed * 0.12f);
	trace_t trace;
	// A wall detour must get far enough around the obstacle to see the goal,
	// rather than alternate direct and sideways movement at its near corner.
	if ((state->kind == CROWD_WALL || state->kind == CROWD_RETREAT) && state->holdUntil > level.time) {
		// An actual sealed route needs the existing route planner. Do not
		// keep suppressing its stuck recovery with an endless wall detour.
		if (level.time - state->detourStarted > 4000) {
			state->kind = CROWD_NONE;
			state->retryAfter = level.time + 3000;
			return qfalse;
		}
		vec3_t toGoal, end;
		VectorSubtract(goal, self->client->ps.origin, toGoal);
		toGoal[2] = 0;
		float distance = VectorNormalize(toGoal);
		VectorMA(self->client->ps.origin, fminf(distance, 192), toGoal, end);
		G_TraceWalkableSlope(self, self->client->ps.origin, end,
			(self->clipmask | CONTENTS_BOTCLIP) & ~CONTENTS_BODY, &trace);
		if (trace.startsolid || trace.allsolid || trace.fraction < 1.0f) {
			// Only the explicitly less-preferred tangent may turn back once
			// the body that blocked the useful tangent has cleared it. Primary
			// wall/pillar detours keep their original direction and lifetime.
			if (state->kind == CROWD_RETREAT) {
				vec3_t preferred;
				VectorScale(state->direction, -1, preferred);
				if (DotProduct(toGoal, preferred) > .05f) {
					const qboolean longClear = G_CrowdProbe(self, preferred, 38, &trace);
					if (longClear && G_CrowdOpensGoal(self, preferred, 38, goal))
						return G_CrowdRemember(self, state, preferred, CROWD_WALL, out);
					if ((longClear || (trace.entityNum >= 0 && trace.entityNum < ENTITYNUM_WORLD &&
						g_entities[trace.entityNum].client)) &&
						G_CrowdProbe(self, preferred, 12, &trace) &&
						G_CrowdOpensGoal(self, preferred, 12, goal))
						return G_CrowdRemember(self, state, preferred, CROWD_SIDE, out);
				}
			}
			if (G_CrowdProbe(self, state->direction, 38, &trace))
				return G_CrowdRemember(self, state, state->direction, state->kind, out);
		}
	}
	if (G_CrowdProbe(self, travel, reach, &trace)) {
		state->kind = CROWD_NONE;
		state->blockedSince = 0;
		return qfalse;
	}
	if (!trace.startsolid && !trace.allsolid && trace.fraction >= 1.0f) {
		// No actor or wall blocks the original command. Its walking/drop
		// policy belongs to the final movement guard; a more conservative
		// sidestep support bound is not a reason to orbit along a cliff.
		// A bank can require a short alignment step before the authored
		// line enters the bridge. Only choose a supported corridor whose
		// virtual endpoint opens a supported continuation toward the goal.
		// A bare cliff with no such continuation supplies no detour here.
		if (!G_CheckGroundPath(self, travel, reach, 64)) {
			vec3_t side = {travel[1], -travel[0], 0};
			static const float along[4] = {0.258819f, 0.258819f, 0, 0};
			static const float across[4] = {0.965926f, -0.965926f, 1, -1};
			for (int turn = 0; turn < 4; ++turn) {
				vec3_t align;
				VectorScale(travel, along[turn], align);
				VectorMA(align, across[turn], side, align);
				trace_t clear;
				if (!G_CrowdProbe(self, align, 38, &clear)) continue;
				for (int distance = 38; distance <= 128; distance += 90) {
					vec3_t end, onward;
					VectorMA(self->client->ps.origin, distance, align, end);
					G_TraceWalkableSlope(self, self->client->ps.origin, end,
						(self->clipmask | CONTENTS_BOTCLIP) & ~CONTENTS_BODY, &clear);
					if (clear.startsolid || clear.allsolid || clear.fraction < 1.0f ||
						!G_CheckGroundPath(self, align, distance, STEPSIZE * 2)) continue;
					VectorSubtract(goal, clear.endpos, onward);
					onward[2] = 0;
					const float remaining = VectorNormalize(onward);
					if (remaining > 1 && G_CheckGroundPathAt(self, clear.endpos, onward,
						fminf(192, remaining), 64))
						return G_CrowdRemember(self, state, align, CROWD_SIDE, out);
				}
			}
		}
		state->kind = CROWD_NONE;
		state->blockedSince = 0;
		return qfalse;
	}
	// Match Pmove's first contact-plane clip before deciding which body
	// actually stops a nearly parallel file. A touching shoulder can mask
	// an opposing actor ahead; keep every body solid in this one re-probe.
	if (!trace.startsolid && !trace.allsolid && trace.fraction * reach <= 4 &&
		trace.entityNum >= 0 && trace.entityNum < ENTITYNUM_WORLD &&
		g_entities[trace.entityNum].client && fabsf(trace.plane.normal[2]) < .05f) {
		const float into = DotProduct(travel, trace.plane.normal);
		if (into < 0 && into > -.35f) {
			vec3_t slide;
			VectorMA(travel, -into, trace.plane.normal, slide);
			if (VectorNormalize(slide) > .9f) {
				trace_t obstruction;
				if (G_CrowdProbe(self, slide, reach, &obstruction))
					return G_CrowdRemember(self, state, slide, CROWD_SIDE, out);
				if (!obstruction.startsolid && !obstruction.allsolid &&
					obstruction.entityNum != trace.entityNum &&
					obstruction.entityNum >= 0 && obstruction.entityNum < ENTITYNUM_WORLD &&
					g_entities[obstruction.entityNum].client) {
					VectorCopy(slide, travel);
					trace = obstruction;
				}
			}
		}
	}
	if (state->blocker != trace.entityNum || !state->blockedSince) {
		state->blocker = trace.entityNum;
		state->blockedSince = level.time;
	}
	vec3_t right = {travel[1], -travel[0], 0}, candidate;
	trace_t candidateTrace;
	qboolean actor = trace.entityNum >= 0 && trace.entityNum < ENTITYNUM_WORLD &&
		g_entities[trace.entityNum].client;
	const qboolean directActor = actor;
	trace_t alignmentBlocker;
	alignmentBlocker.entityNum = ENTITYNUM_NONE;

	// Preserve a moving file before trying lateral bypasses. A shoulder
	// beside us is not a leader, and an old cached heading is not proof
	// that a parked actor is still following its route.
    qboolean parkedNPCHead = qfalse;
	if (actor) {
		gentity_t *front = &g_entities[trace.entityNum];
		crowdAvoid_t *frontState = G_CrowdState(front);
		vec3_t heading, offset;
		if (frontState->sampleTime > level.time - 500)
			VectorCopy(frontState->desired, heading);
		else VectorClear(heading);
		if (!VectorNormalize(heading)) {
			VectorCopy(front->client->ps.velocity, heading);
			heading[2] = 0;
			VectorNormalize(heading);
		}
        // R188 fast path assumes a shared heading implies forward progress.
        // Only a *stalled squad NPC* at the true head may lose that privilege;
        // bot-vs-bot directional traffic stays unchanged and keeps its working
        // 128-bot narrow-hall right-of-way.
        if (front->NPC && G_CrowdNPCPhysicallyStalled(front, frontState) &&
            !frontState->requestPriority && !frontState->mergeOwner &&
            !frontState->groundCount &&
            (!frontState->blockedSince || frontState->blocker == ENTITYNUM_WORLD)) {
            vec3_t onward, axis;
            trace_t freeStep;
            VectorCopy(heading, onward);
            if (VectorNormalize(onward) < 0.1f) VectorCopy(travel, onward);
            parkedNPCHead = G_CrowdNarrow(front, onward, axis) &&
                G_CrowdProbe(front, onward, 24, &freeStep);
        }
		VectorSubtract(front->client->ps.origin, self->client->ps.origin, offset);
		const float half = fabsf(right[0]) * fmaxf(-self->r.mins[0], self->r.maxs[0]) +
			fabsf(right[1]) * fmaxf(-self->r.mins[1], self->r.maxs[1]);
		if (!parkedNPCHead && DotProduct(travel, heading) > .5f && DotProduct(offset, travel) > half &&
			fabsf(DotProduct(offset, right)) < half + 2) {
			if (G_CrowdProbe(self, travel, 12, &candidateTrace))
				return G_CrowdRemember(self, state, travel, CROWD_SIDE, out);
			return G_CrowdRemember(self, state, vec3_origin, CROWD_WAIT, out);
		}
	}
	// Repeated side candidates can orbit the same parked firing actor forever.
	// Once an ordinary bypass has had time to work, request its existing short
	// clearance before another side-step early return. A clear route resets
	// blockedSince, and moving actors continue to own their normal route.
	if (actor && level.time - state->blockedSince >= 1500) {
		gentity_t *blocker = &g_entities[trace.entityNum];
		if (G_CrowdWalker(blocker)) {
			crowdAvoid_t *other = G_CrowdState(blocker);
            const qboolean stationary =
                VectorLengthSquared(blocker->client->ps.velocity) < 25.0f;
            const qboolean stalledFile = other->blockedSince > 0 &&
                level.time - other->blockedSince > 1800 &&
                VectorLengthSquared(self->client->ps.velocity) < 25.0f;
            /* An NPC at the front of a blocked single-file column may keep
             * reporting nonzero intent even though it has not moved for
             * seconds. Treat that as a physical jam, not a flowing queue.
             * Existing yield logic checks support and real collision. */
            /* The extra stalled-flow clearance applies only to actual
             * NPC follower-on-follower deadlocks. Bot waypoint files already
             * have directional traffic priority; applying it to every bot in
             * a dense two-way corridor made 128-bot queues collapse. */
            if (stationary && (VectorLengthSquared(other->desired)<.001f ||
                (stalledFile && self->NPC && blocker->NPC) || parkedNPCHead))
                G_CrowdRequestYield(blocker, travel, 0, self->client->ps.origin);
		}
	}
	if (!actor && trace.entityNum == ENTITYNUM_WORLD && fabsf(trace.plane.normal[2]) < 0.7f) {
		VectorSet(candidate, trace.plane.normal[1], -trace.plane.normal[0], 0);
		if (VectorNormalize(candidate) > 0.0f) {
			vec3_t toGoal;
			VectorSubtract(goal, self->client->ps.origin, toGoal);
			toGoal[2] = 0;
			VectorNormalize(toGoal);
			const float progress = DotProduct(candidate, toGoal);
			// An approach outside a doorway must follow its front face toward
			// the opening, not walk thousands of units toward the wall's end.
			// At a head-on pillar both tangents tie; keep the right-hand rule.
			if (progress < -0.05f || (fabsf(progress) <= 0.05f && DotProduct(candidate, right) < 0))
				VectorScale(candidate, -1, candidate);
			if (G_CrowdProbe(self, candidate, 38, &candidateTrace))
				return G_CrowdRemember(self, state, candidate, CROWD_WALL, out);
			if (candidateTrace.entityNum >= 0 && candidateTrace.entityNum < ENTITYNUM_WORLD &&
				g_entities[candidateTrace.entityNum].client) {
				trace_t shortTrace;
				// Close a usable gap toward the opening before backing away.
				// Both strides retain every body and continuous floor support.
				if (G_CrowdProbe(self, candidate, 12, &shortTrace))
					return G_CrowdRemember(self, state, candidate, CROWD_SIDE, out);
				alignmentBlocker = candidateTrace;
				// The original trace hit the wall, so the ordinary idle-body
				// handoff above never saw this blocked useful tangent. Ask its
				// parked actor to clear this actual local flow, not to move
				// along the original direction into the wall.
				gentity_t *blocker = &g_entities[candidateTrace.entityNum];
				if (level.time - state->blockedSince >= 1500 && G_CrowdWalker(blocker)) {
					crowdAvoid_t *other = G_CrowdState(blocker);
					if (VectorLengthSquared(other->desired) < 0.001f &&
						VectorLengthSquared(blocker->client->ps.velocity) < 25.0f)
						G_CrowdRequestYield(blocker, candidate, 0, self->client->ps.origin);
				}
			}
			VectorScale(candidate, -1, candidate);
			if (G_CrowdProbe(self, candidate, 38, &candidateTrace))
				return G_CrowdRemember(self, state, candidate,
					fabsf(progress) > .05f ? CROWD_RETREAT : CROWD_WALL, out);
		}
	}
	// Both directions choose their own right shoulder first. Opposing streams
	// therefore separate consistently instead of flipping sides each frame.
	VectorAdd(travel, right, candidate);
	VectorNormalize(candidate);
	if (G_CrowdProbe(self, candidate, 38, &candidateTrace))
		return G_CrowdRemember(self, state, candidate, CROWD_SIDE, out);
	if (G_CrowdProbe(self, right, 38, &candidateTrace))
		return G_CrowdRemember(self, state, right, CROWD_SIDE, out);
	VectorScale(right, -1, candidate);
	if (G_CrowdProbe(self, candidate, 38, &candidateTrace))
		return G_CrowdRemember(self, state, candidate, actor ? CROWD_SIDE : CROWD_WALL, out);
	if (!actor && alignmentBlocker.entityNum != ENTITYNUM_NONE) {
		trace = alignmentBlocker;
		actor = qtrue;
	}
	if (actor) {
		gentity_t *blocker = &g_entities[trace.entityNum];
		crowdAvoid_t *other = G_CrowdState(blocker);
		vec3_t otherMove;
		VectorCopy(other->desired, otherMove);
		if (!VectorNormalize(otherMove)) {
			VectorCopy(blocker->client->ps.velocity, otherMove);
			otherMove[2] = 0;
			VectorNormalize(otherMove);
		}
		if (DotProduct(travel, otherMove) > 0.5f &&
			G_CrowdProbe(self, travel, 12, &candidateTrace)) {
			// A full look-ahead can contain a teammate while the next short
			// stride is clear. Follow the moving file instead of requiring a
			// permanent 60-unit empty gap in a packed passage.
			return G_CrowdRemember(self, state, travel, CROWD_SIDE, out);
		}
		vec3_t mergeFlow;
		if (G_CrowdMergeFace(self, blocker, state, other, mergeFlow)) {
			gentity_t *yielding = self->s.number < blocker->s.number ? blocker : self;
			gentity_t *owner = yielding == self ? blocker : self;
			VectorScale(mergeFlow, -1, mergeFlow);
			G_CrowdRequestYieldFor(yielding, mergeFlow, 1, owner->client->ps.origin, owner);
			if (yielding == self && state->requestUntil > level.time)
				return G_CrowdYield(self, state, out);
			return G_CrowdRemember(self, state, vec3_origin, CROWD_WAIT, out);
		}
		if (!directActor)
			return G_CrowdRemember(self, state, vec3_origin, CROWD_WAIT, out);
		if (DotProduct(travel, otherMove) < -0.5f) {
			// All head-on crowds need stable short clearance. Only a proven
			// single-file conflict may hold its column after clearing the lane.
			vec3_t flow;
			const int clearancePriority = G_CrowdNarrow(self, travel, flow) ? 2 : 1;
			// Use one stable world-axis ordering and propagate a short, checked
			// back-out request through the yielding queue to its open shoulder.
			// Priority 1 ends with this clearance; priority 2 also reserves the
			// proved single-file lane until its current column has passed.
			float priority = fabsf(flow[0]) >= fabsf(flow[1]) ? flow[0] : flow[1];
			if (priority < 0) {
				VectorScale(flow, -1, flow);
				G_CrowdRequestYield(self, flow, clearancePriority, self->client->ps.origin);
				if (state->requestUntil > level.time)
					return G_CrowdYield(self, state, out);
				return qfalse;
			}
			G_CrowdRequestYield(blocker, flow, clearancePriority, self->client->ps.origin);
		} else if (level.time - state->blockedSince >= 250 &&
			(DotProduct(travel, otherMove) < -0.5f ||
			(VectorLengthSquared(other->desired) < 0.001f &&
			VectorLengthSquared(blocker->client->ps.velocity) < 25.0f))) {
			G_CrowdRequestYield(blocker, travel, 0, self->client->ps.origin);
		}
	}
	return G_CrowdRemember(self, state, vec3_origin, CROWD_WAIT, out);
}

/* Development snippet: embed after G_CrowdState in g_navnew.c.
 * Private bounded ground-route search; it never owns an actor's movement.
 * The initial real-hull seed escapes an already touching start. Its endpoint
 * must fit a query-only 1-unit XY margin. All internal/goal/smoothed legs use
 * that margin, and the original first seed is never smoothed away.
 */
typedef struct {
    int count;
    qboolean duck;
    vec3_t mins, maxs;
    vec3_t points[16];
} crowdGroundPath_t;
enum { CROWD_GROUND_PENDING, CROWD_GROUND_FAILED, CROWD_GROUND_READY };

#define CGS_SPAN 20
#define CGS_WIDTH (CGS_SPAN * 2 + 1)
#define CGS_HEIGHTS 65
#define CGS_NODES 512
#define CGS_PROOFS 32
#define CGS_LEG_PROOFS 4
#define CGS_ENTRY_PROOFS 2
#define CGS_OPS 256
#define CGS_MARGIN 1.0f
#define CGS_QUEUE_MSEC 12000
#define CGS_JOB_MSEC 6000
#define CGS_STAND_MSEC 3000
#define CGS_HEARTBEAT_MSEC 500
enum { CGS_NONE, CGS_QUEUED, CGS_ACTIVE, CGS_READY, CGS_FAILED };
enum { CGS_SEED, CGS_SEED_CLEAR, CGS_POP, CGS_GOAL, CGS_NEIGHBOR,
    CGS_RAW, CGS_ENTRY, CGS_ENTRY_CLEAR, CGS_SMOOTH,
    CGS_DELIVER_ENTRY, CGS_DELIVER_CLEAR, CGS_DELIVER_GOAL };

typedef struct {
    gclient_t *client;
    gNPC_t *npc;
    gentity_t *npcGoal;
    int state, previous, next, job, generation, spawn, mask;
    int queuedAt, touchedAt;
    qboolean canDuck;
    float standHeight, crouchHeight;
    vec3_t origin, goal, liveGoal, mins, maxs;
} crowdGroundRequest_t;

typedef struct {
    vec3_t point;
    float cost, estimate;
    int x, y, parent, heap;
} crowdGroundNode_t;

typedef struct {
    int owner, startedAt, phase, seed, current, neighbor;
    qboolean duck;
    int count, heapCount, rawCount, rawCursor, smoothFrom, smoothTo;
    float baseX, baseY;
    crowdGroundNode_t nodes[CGS_NODES];
    int heap[CGS_NODES];
    int slots[CGS_WIDTH * CGS_WIDTH * CGS_HEIGHTS];
    vec3_t raw[CGS_NODES + 1], temporary, smoothOrigin, deliveredOrigin, deliveredGoal;
    crowdGroundPath_t result;
} crowdGroundJob_t;

static crowdGroundRequest_t crowdGroundRequests[MAX_GENTITIES];
static crowdGroundJob_t crowdGroundJobs[2];
static int crowdGroundHead, crowdGroundTail, crowdGroundTurn;
static int crowdGroundMapTime, crowdGroundLastTime, crowdGroundFrame;
static int crowdGroundProofs, crowdGroundOps;

static void G_CrowdGroundClock(void)
{
    if (crowdGroundMapTime != level.startTime || level.time < crowdGroundLastTime) {
        memset(crowdGroundRequests, 0, sizeof(crowdGroundRequests));
        memset(crowdGroundJobs, 0, sizeof(crowdGroundJobs));
        crowdGroundHead = crowdGroundTail = crowdGroundTurn = 0;
        crowdGroundMapTime = level.startTime;
        crowdGroundFrame = level.time;
        crowdGroundProofs = crowdGroundOps = 0;
    }
    crowdGroundLastTime = level.time;
    if (crowdGroundFrame != level.time) {
        crowdGroundFrame = level.time;
        crowdGroundProofs = crowdGroundOps = 0;
    }
}

static qboolean G_CrowdGroundEligible(gentity_t *self)
{
    if (!self || self->s.number < 0 || self->s.number >= ENTITYNUM_WORLD ||
        self != &g_entities[self->s.number] || !G_CrowdWalker(self) ||
        self->client->passUntil > level.time || self->client->passUsedUntil > level.time ||
        self->client->pers.cmd.upmove > 0 ||
        (self->client->ps.pm_time > 0 && (self->client->ps.pm_flags &
            (PMF_TIME_KNOCKBACK | PMF_TIME_NOFRICTION | PMF_TIME_WATERJUMP))) ||
        (self->NPC && trap_ICARUS_TaskIDPending(self, TID_MOVE_NAV))) return qfalse;
    crowdAvoid_t *state = G_CrowdState(self);
    return state->requestUntil <= level.time && !state->requestPriority && !state->mergeOwner;
}

static qboolean G_CrowdGroundFinitePoint(const vec3_t point)
{
    for (int k = 0; k < 3; ++k)
        if (!(point[k] >= -1048576 && point[k] <= 1048576)) return qfalse;
    return qtrue;
}

/* PM_CheckDuck supports the ordinary humanoid animation set. A class
 * without a crouch pose must never receive a fabricated small collision box. */
static qboolean G_CrowdGroundDuckClass(int type)
{
    switch (type) {
    case CLASS_NONE: case CLASS_PLAYER: case CLASS_BARTENDER: case CLASS_BESPIN_COP:
    case CLASS_COMMANDO: case CLASS_DESANN: case CLASS_GALAK: case CLASS_GRAN:
    case CLASS_IMPERIAL: case CLASS_IMPWORKER: case CLASS_JAN: case CLASS_JEDI:
    case CLASS_KYLE: case CLASS_LANDO: case CLASS_LUKE: case CLASS_MONMOTHA:
    case CLASS_MORGANKATARN: case CLASS_PRISONER: case CLASS_REBEL: case CLASS_REBORN:
    case CLASS_REELO: case CLASS_RODIAN: case CLASS_SHADOWTROOPER: case CLASS_STORMTROOPER:
    case CLASS_SQUADTEAM: case CLASS_SQUADTEAM_MELEE: case CLASS_SWAMPTROOPER:
    case CLASS_TAVION: case CLASS_TRANDOSHAN: case CLASS_UGNAUGHT: case CLASS_JAWA:
    case CLASS_WEEQUAY: case CLASS_BOBAFETT: case CLASS_SABOTEUR: case CLASS_ALORA:
    case CLASS_ROCKETTROOPER: case CLASS_HAZARD_TROOPER: case CLASS_TUSKEN:
        return qtrue;
    default: return qfalse;
    }
}

static qboolean G_CrowdGroundCanDuck(const gentity_t *self)
{
    if (!self || !self->client || self->localAnimIndex < 0 || self->localAnimIndex > 1 || self->m_pVehicle ||
        self->client->ps.m_iVehicleNum || !G_CrowdGroundDuckClass(self->client->NPC_class) ||
        (self->s.eType == ET_NPC && !G_CrowdGroundDuckClass(self->s.NPC_class)) ||
        (self->NPC && self->s.NPC_class == CLASS_NONE && self->client->NPC_class == CLASS_NONE)) return qfalse;
    const playerState_t *ps = &self->client->ps;
    if (ps->pm_type != PM_NORMAL || (ps->pm_flags & (PMF_FIX_MINS | PMF_ROLLING)) ||
        !(ps->standheight > ps->crouchheight + 4 && ps->standheight <= 256 &&
          ps->crouchheight > self->r.mins[2] + 8) ||
        (fabsf(self->r.maxs[2] - ps->standheight) > .01f &&
         fabsf(self->r.maxs[2] - ps->crouchheight) > .01f)) return qfalse;
    // PM_CheckDuck fixes client-player XY bounds to this footprint.
    if (ps->clientNum < MAX_CLIENTS && (self->r.mins[0] != -15 || self->r.mins[1] != -15 ||
        self->r.maxs[0] != 15 || self->r.maxs[1] != 15)) return qfalse;
    return qtrue;
}

/* The only stance-dependent bounds are on a private query copy. Ordinary
 * negative usercmd.upmove must establish the same hull through PM_CheckDuck
 * before a follower can execute a crouch path. */
static qboolean G_CrowdGroundPlanHull(gentity_t *self, qboolean duck, gentity_t *query)
{
    if (!self || !self->client || !query) return qfalse;
    const qboolean canDuck = G_CrowdGroundCanDuck(self);
    if (duck && !canDuck) return qfalse;
    *query = *self;
    if (canDuck) query->r.maxs[2] = duck ? self->client->ps.crouchheight : self->client->ps.standheight;
    return qtrue;
}

/* Expected PM_CheckDuck top-height transitions preserve request identity.
 * Foot position, lateral dimensions, heights and collision mask stay bound. */
static qboolean G_CrowdGroundRequestHull(gentity_t *self, const crowdGroundRequest_t *request)
{
    if (memcmp(self->r.mins, request->mins, sizeof(vec3_t)) ||
        self->r.maxs[0] != request->maxs[0] || self->r.maxs[1] != request->maxs[1] ||
        self->client->ps.standheight != request->standHeight ||
        self->client->ps.crouchheight != request->crouchHeight) return qfalse;
    if (!request->canDuck) return memcmp(self->r.maxs, request->maxs, sizeof(vec3_t)) == 0;
    return G_CrowdGroundCanDuck(self) &&
        (fabsf(self->r.maxs[2] - request->standHeight) <= .01f ||
         fabsf(self->r.maxs[2] - request->crouchHeight) <= .01f);
}

static void G_CrowdGroundQueryHull(gentity_t *self, gentity_t *query, qboolean margin)
{
    *query = *self;
    if (margin) for (int k = 0; k < 2; ++k) {
        query->r.mins[k] -= CGS_MARGIN;
        query->r.maxs[k] += CGS_MARGIN;
    }
}

/* One original-hull or FOUR robust geometry proofs. Body contents are excluded only by the retained
 * geometry query; the actor's real hull/mask and later Pmove stay unchanged. */
static qboolean G_CrowdGroundAdvance(gentity_t *self, const vec3_t start,
    float x, float y, qboolean margin, vec3_t end)
{
    vec3_t direction = {x - start[0], y - start[1], 0};
    const float distance = VectorNormalize(direction);
    if (!(distance > .001f && distance <= 192)) return qfalse;
    if (!G_FindGroundPathAt(self, start, direction, distance, STEPSIZE * 2, end) ||
        fabsf(end[0] - x) > .02f || fabsf(end[1] - y) > .02f) return qfalse;
    if (margin) {
        gentity_t query;
        vec3_t padded;
        G_CrowdGroundQueryHull(self, &query, qtrue);
        if (!G_FindGroundPathAt(&query, start, direction, distance, STEPSIZE * 2, padded) ||
            fabsf(padded[0] - x) > .02f || fabsf(padded[1] - y) > .02f ||
            fabsf(padded[2] - end[2]) > 1) return qfalse;
        // Inflating a hull alone can still preserve a numerical trace seam.
        // Two parallel real-hull samples reject exact-line-only solutions.
        // All FOUR calls are reserved in the shared proof budget.
        const vec3_t side = {-direction[1] * .25f, direction[0] * .25f, 0};
        for (int sign = -1; sign <= 1; sign += 2) {
            vec3_t shifted, actual;
            VectorMA(start, sign, side, shifted);
            if (!G_FindGroundPathAt(self, shifted, direction, distance, STEPSIZE * 2, actual) ||
                fabsf(actual[0] - (x + sign * side[0])) > .02f ||
                fabsf(actual[1] - (y + sign * side[1])) > .02f ||
                fabsf(actual[2] - end[2]) > 1) return qfalse;
        }
    }
    // Canonicalize only sub-.02-unit query arithmetic, never the actor.
    // The full margin and parallel proofs above still cover this point.
    end[0] = x; end[1] = y;
    return qtrue;
}

/* One bounded standing-clearance/support proof, also used for a zero-length
 * internal leg. G_FindGroundPathAt(distance=0) alone would prove neither. */
static qboolean G_CrowdGroundStandingClear(gentity_t *self, const vec3_t point)
{
    gentity_t query;
    G_CrowdGroundQueryHull(self, &query, qtrue);
    const int mask = (query.clipmask | MASK_SOLID | CONTENTS_BOTCLIP |
        CONTENTS_LAVA | CONTENTS_SLIME) & ~(CONTENTS_BODY | CONTENTS_CORPSE);
    const int hazards = CONTENTS_BOTCLIP | CONTENTS_LAVA | CONTENTS_SLIME;
    trace_t trace;
    trap_Trace(&trace, point, query.r.mins, query.r.maxs, point, self->s.number, mask);
    if (trace.startsolid || trace.allsolid || trace.fraction < 1 || (trace.contents & hazards)) return qfalse;
    vec3_t below, feet;
    VectorCopy(point, below); below[2] -= STEPSIZE * 2 + .25f;
    trap_Trace(&trace, point, query.r.mins, query.r.maxs, below, self->s.number, mask);
    if (trace.startsolid || trace.allsolid || trace.fraction >= 1 ||
        trace.entityNum != ENTITYNUM_WORLD || trace.plane.normal[2] < .7f ||
        (trace.contents & hazards) || fabsf(trace.endpos[2] - point[2]) > 1) return qfalse;
    VectorCopy(point, feet); feet[2] += query.r.mins[2] + .25f;
    VectorCopy(feet, below); below[2] -= STEPSIZE * 2 + .5f;
    const vec3_t centerMins = {-2, -2, 0}, centerMaxs = {2, 2, 0};
    trap_Trace(&trace, feet, centerMins, centerMaxs, below, self->s.number, mask);
    return !trace.startsolid && !trace.allsolid && trace.fraction < 1 &&
        trace.entityNum == ENTITYNUM_WORLD && trace.plane.normal[2] >= .7f &&
        !(trace.contents & hazards) && !(trap_PointContents(feet, self->s.number) & hazards);
}

/* Public-to-this-file robust leg proof: reserve FOUR units, including
 * parallel checks. Callers outside search pay their own fixed budget. */
static qboolean G_CrowdGroundProveHullLeg(gentity_t *self, const vec3_t start,
    const vec3_t target, vec3_t end)
{
    const float x = target[0] - start[0], y = target[1] - start[1];
    if (x * x + y * y <= .000001f) {
        if (fabsf(start[2] - target[2]) > 1 || !G_CrowdGroundStandingClear(self, start)) return qfalse;
        VectorCopy(start, end); return qtrue;
    }
    return G_CrowdGroundAdvance(self, start, target[0], target[1], qtrue, end) &&
        fabsf(end[2] - target[2]) <= 1;
}

/* Initial entry only: TWO proof units. It is an actual full-hull movement to
 * a nearby margin-clear cell, not a margin-free shortcut through the route. */
static qboolean G_CrowdGroundProveHullEntry(gentity_t *self, const vec3_t start,
    const vec3_t target, vec3_t end)
{
    if (DistanceSquared(start, target) > 80 * 80) return qfalse;
    const float x = target[0] - start[0], y = target[1] - start[1];
    if (x * x + y * y <= .000001f) VectorCopy(start, end);
    else if (!G_CrowdGroundAdvance(self, start, target[0], target[1], qfalse, end)) return qfalse;
    return fabsf(end[2] - target[2]) <= 1 && G_CrowdGroundStandingClear(self, end);
}

static qboolean G_CrowdGroundProveLeg(gentity_t *self, const vec3_t start,
    const vec3_t target, qboolean duck, vec3_t end)
{
    gentity_t query;
    return G_CrowdGroundPlanHull(self, duck, &query) &&
        G_CrowdGroundProveHullLeg(&query, start, target, end);
}

static qboolean G_CrowdGroundProveEntry(gentity_t *self, const vec3_t start,
    const vec3_t target, qboolean duck, vec3_t end)
{
    gentity_t query;
    return G_CrowdGroundPlanHull(self, duck, &query) &&
        G_CrowdGroundProveHullEntry(&query, start, target, end);
}

static void G_CrowdGroundUnqueue(int number)
{
    crowdGroundRequest_t *request = &crowdGroundRequests[number];
    if (request->previous) crowdGroundRequests[request->previous - 1].next = request->next;
    else crowdGroundHead = request->next;
    if (request->next) crowdGroundRequests[request->next - 1].previous = request->previous;
    else crowdGroundTail = request->previous;
    request->next = request->previous = 0;
}

static void G_CrowdGroundRelease(int number, int state)
{
    crowdGroundRequest_t *request = &crowdGroundRequests[number];
    if (request->state == CGS_QUEUED) G_CrowdGroundUnqueue(number);
    if (request->job && crowdGroundJobs[request->job - 1].owner == number + 1)
        crowdGroundJobs[request->job - 1].owner = 0;
    request->job = 0;
    request->state = state;
}

static void G_CrowdGroundSearchCancel(gentity_t *self)
{
    G_CrowdGroundClock();
    if (!self || self->s.number < 0 || self->s.number >= ENTITYNUM_WORLD) return;
    G_CrowdGroundRelease(self->s.number, CGS_NONE);
    memset(&crowdGroundRequests[self->s.number], 0, sizeof(crowdGroundRequests[0]));
}

static qboolean G_CrowdGroundRequestValid(int number)
{
    crowdGroundRequest_t *request = &crowdGroundRequests[number];
    gentity_t *self = &g_entities[number];
    if (!G_CrowdGroundEligible(self) || !G_CrowdGroundFinitePoint(self->client->ps.origin) ||
        self->client != request->client || self->NPC != request->npc ||
        self->s.userInt2 != request->generation ||
        self->client->ps.persistant[PERS_SPAWN_COUNT] != request->spawn ||
        (self->NPC && self->NPC->goalEntity != request->npcGoal) || self->clipmask != request->mask ||
        !G_CrowdGroundRequestHull(self, request) ||
        DistanceSquared(self->client->ps.origin, request->origin) > 8 * 8 ||
        level.time - request->touchedAt > CGS_HEARTBEAT_MSEC ||
        (request->state == CGS_QUEUED && level.time - request->queuedAt > CGS_QUEUE_MSEC)) return qfalse;
    return !request->job || level.time - crowdGroundJobs[request->job - 1].startedAt <= CGS_JOB_MSEC;
}

static void G_CrowdGroundHeapUp(crowdGroundJob_t *job, int node)
{
    int at = job->nodes[node].heap;
    if (at < 0) {at = job->heapCount++; job->nodes[node].heap = at;}
    while (at > 0) {
        const int parent = (at - 1) / 2, other = job->heap[parent];
        if (job->nodes[other].estimate <= job->nodes[node].estimate) break;
        job->heap[at] = other; job->nodes[other].heap = at; at = parent;
    }
    job->heap[at] = node; job->nodes[node].heap = at;
}

static int G_CrowdGroundHeapPop(crowdGroundJob_t *job)
{
    if (!job->heapCount) return -1;
    const int result = job->heap[0], last = job->heap[--job->heapCount];
    int at = 0;
    while (at * 2 + 1 < job->heapCount) {
        int child = at * 2 + 1;
        if (child + 1 < job->heapCount &&
            job->nodes[job->heap[child + 1]].estimate < job->nodes[job->heap[child]].estimate) ++child;
        const int other = job->heap[child];
        if (job->nodes[other].estimate >= job->nodes[last].estimate) break;
        job->heap[at] = other; job->nodes[other].heap = at; at = child;
    }
    if (job->heapCount) {job->heap[at] = last; job->nodes[last].heap = at;}
    job->nodes[result].heap = -2;
    return result;
}

static void G_CrowdGroundNode(crowdGroundJob_t *job, crowdGroundRequest_t *request,
    int x, int y, const vec3_t point, int parent)
{
    const int z = (int)floorf((point[2] - request->origin[2]) / 16 + .5f) + 32;
    if (abs(x) > CGS_SPAN || abs(y) > CGS_SPAN || z < 0 || z >= CGS_HEIGHTS ||
        fabsf(point[0] - request->origin[0]) > 320 || fabsf(point[1] - request->origin[1]) > 320) return;
    const int key = (z * CGS_WIDTH + y + CGS_SPAN) * CGS_WIDTH + x + CGS_SPAN;
    const float cost = job->nodes[parent].cost + Distance(job->nodes[parent].point, point);
    int node = job->slots[key];
    if (node >= 0 && (job->nodes[node].heap == -2 || job->nodes[node].cost <= cost)) return;
    if (node < 0) {
        if (job->count >= CGS_NODES) return;
        node = job->count++; job->slots[key] = node;
        job->nodes[node].heap = -1;
    }
    crowdGroundNode_t *entry = &job->nodes[node];
    VectorCopy(point, entry->point); entry->x = x; entry->y = y; entry->parent = parent;
    entry->cost = cost;
    vec3_t difference; VectorSubtract(request->goal, point, difference); difference[2] = 0;
    entry->estimate = cost + VectorLength(difference);
    G_CrowdGroundHeapUp(job, node);
}

static void G_CrowdGroundStartJob(int slot, int number)
{
    crowdGroundRequest_t *request = &crowdGroundRequests[number];
    crowdGroundJob_t *job = &crowdGroundJobs[slot];
    memset(job, 0, sizeof(*job)); memset(job->slots, 0xff, sizeof(job->slots));
    job->owner = number + 1; job->startedAt = level.time; job->phase = CGS_SEED;
    job->count = 1; job->nodes[0].parent = -1; job->nodes[0].heap = -2;
    VectorCopy(request->origin, job->nodes[0].point);
    job->baseX = floorf(request->origin[0] / 16) * 16;
    job->baseY = floorf(request->origin[1] / 16) * 16;
    request->state = CGS_ACTIVE; request->job = slot + 1;
    gentity_t query;
    G_CrowdGroundPlanHull(&g_entities[number], qfalse, &query);
    VectorCopy(query.r.mins, job->result.mins); VectorCopy(query.r.maxs, job->result.maxs);
}

/* One optional crouch phase shares the original job's total deadline and
 * global proof budget. Restarting a stance never renews its ownership lease. */
static qboolean G_CrowdGroundTryDuck(crowdGroundJob_t *job)
{
    const int number = job->owner - 1;
    crowdGroundRequest_t *request = &crowdGroundRequests[number];
    if (job->duck || !request->canDuck) return qfalse;
    const int startedAt = job->startedAt;
    G_CrowdGroundStartJob((int)(job - crowdGroundJobs), number);
    job->startedAt = startedAt; job->duck = job->result.duck = qtrue;
    gentity_t query;
    if (!G_CrowdGroundPlanHull(&g_entities[number], qtrue, &query)) return qfalse;
    VectorCopy(query.r.mins, job->result.mins); VectorCopy(query.r.maxs, job->result.maxs);
    return qtrue;
}

static void G_CrowdGroundNoPath(crowdGroundJob_t *job)
{
    const int number = job->owner - 1;
    if (!G_CrowdGroundTryDuck(job)) G_CrowdGroundRelease(number, CGS_FAILED);
}

/* A work unit reserves at most four geometry proofs and bounded metadata.
 * Raw reconstruction and skipped smoothing candidates also yield. */
static void G_CrowdGroundWork(crowdGroundJob_t *job)
{
    const int number = job->owner - 1;
    crowdGroundRequest_t *request = &crowdGroundRequests[number];
    gentity_t query;
    if (!G_CrowdGroundPlanHull(&g_entities[number], job->duck, &query)) {
        G_CrowdGroundNoPath(job); return;
    }
    gentity_t *self = &query;
    vec3_t end;
    if (job->phase == CGS_SEED) {
        if (job->seed >= 25) {job->phase = CGS_POP; return;}
        const int x = job->seed % 5 - 2, y = job->seed / 5 - 2;
        ++crowdGroundProofs;
        if (G_CrowdGroundAdvance(self, request->origin, job->baseX + 16 * x,
            job->baseY + 16 * y, qfalse, job->temporary)) job->phase = CGS_SEED_CLEAR;
        else ++job->seed;
    } else if (job->phase == CGS_SEED_CLEAR) {
        ++crowdGroundProofs;
        if (G_CrowdGroundStandingClear(self, job->temporary))
            G_CrowdGroundNode(job, request, job->seed % 5 - 2, job->seed / 5 - 2, job->temporary, 0);
        ++job->seed; job->phase = CGS_SEED;
    } else if (job->phase == CGS_POP) {
        job->current = G_CrowdGroundHeapPop(job);
        if (job->current < 0) {G_CrowdGroundNoPath(job); return;}
        vec3_t difference; VectorSubtract(request->goal, job->nodes[job->current].point, difference); difference[2] = 0;
        job->neighbor = 0;
        job->phase = VectorLengthSquared(difference) <= 48 * 48 ? CGS_GOAL : CGS_NEIGHBOR;
    } else if (job->phase == CGS_GOAL) {
        crowdGroundProofs += CGS_LEG_PROOFS;
        if (G_CrowdGroundProveHullLeg(self, job->nodes[job->current].point, request->goal, end)) {
            VectorCopy(request->goal, job->raw[0]); job->rawCount = 1;
            job->rawCursor = job->current; job->phase = CGS_RAW;
        } else job->phase = CGS_NEIGHBOR;
    } else if (job->phase == CGS_NEIGHBOR) {
        static const int dx[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
        static const int dy[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
        if (job->neighbor >= 8) {job->phase = CGS_POP; return;}
        const int x = job->nodes[job->current].x + dx[job->neighbor];
        const int y = job->nodes[job->current].y + dy[job->neighbor];
        ++job->neighbor;
        if (abs(x) > CGS_SPAN || abs(y) > CGS_SPAN) return;
        crowdGroundProofs += CGS_LEG_PROOFS;
        if (G_CrowdGroundAdvance(self, job->nodes[job->current].point,
            job->baseX + 16 * x, job->baseY + 16 * y, qtrue, end))
            G_CrowdGroundNode(job, request, x, y, end, job->current);
    } else if (job->phase == CGS_RAW) {
        if (job->rawCursor < 0) {
            if (job->rawCount < 3) {G_CrowdGroundNoPath(job); return;}
            job->smoothFrom = job->rawCount - 2; job->phase = CGS_ENTRY; return;
        }
        if (job->rawCount >= CGS_NODES + 1) {G_CrowdGroundNoPath(job); return;}
        VectorCopy(job->nodes[job->rawCursor].point, job->raw[job->rawCount]);
        ++job->rawCount;
        job->rawCursor = job->nodes[job->rawCursor].parent;
    } else if (job->phase == CGS_ENTRY || job->phase == CGS_DELIVER_ENTRY) {
        const qboolean delivery = job->phase == CGS_DELIVER_ENTRY;
        const float *start = delivery ? self->client->ps.origin : request->origin;
        const float *target = delivery ? job->result.points[0] : job->raw[job->smoothFrom];
        ++crowdGroundProofs;
        const float dx = target[0] - start[0], dy = target[1] - start[1];
        qboolean clear;
        if (dx * dx + dy * dy <= .000001f) {VectorCopy(start, job->temporary); clear = qtrue;}
        else clear = G_CrowdGroundAdvance(self, start, target[0], target[1], qfalse, job->temporary);
        if (DistanceSquared(start, target) > 80 * 80 || !clear ||
            fabsf(job->temporary[2] - target[2]) > 1) {G_CrowdGroundNoPath(job); return;}
        if (delivery) VectorCopy(start, job->deliveredOrigin);
        job->phase = delivery ? CGS_DELIVER_CLEAR : CGS_ENTRY_CLEAR;
    } else if (job->phase == CGS_ENTRY_CLEAR || job->phase == CGS_DELIVER_CLEAR) {
        ++crowdGroundProofs;
        if (!G_CrowdGroundStandingClear(self, job->temporary)) {G_CrowdGroundNoPath(job); return;}
        if (job->phase == CGS_DELIVER_CLEAR) {job->phase = CGS_DELIVER_GOAL; return;}
        VectorCopy(job->temporary, job->result.points[0]); job->result.count = 1;
        VectorCopy(job->temporary, job->smoothOrigin); job->smoothTo = 0; job->phase = CGS_SMOOTH;
    } else if (job->phase == CGS_SMOOTH) {
        if (job->smoothFrom == 0) {job->phase = CGS_DELIVER_ENTRY; return;}
        if (job->smoothTo >= job->smoothFrom || job->result.count >= 16) {
            G_CrowdGroundNoPath(job); return;
        }
        const int target = job->smoothTo++;
        if (DistanceSquared(job->smoothOrigin, job->raw[target]) > 128 * 128) return;
        crowdGroundProofs += CGS_LEG_PROOFS;
        if (G_CrowdGroundProveHullLeg(self, job->smoothOrigin, job->raw[target], end)) {
            VectorCopy(target ? end : request->goal, job->result.points[job->result.count]);
            ++job->result.count;
            VectorCopy(end, job->smoothOrigin); job->smoothFrom = target; job->smoothTo = 0;
        }
    } else if (job->phase == CGS_DELIVER_GOAL) {
        const float *start = job->result.count > 1 ? job->result.points[job->result.count - 2] : job->deliveredOrigin;
        crowdGroundProofs += CGS_LEG_PROOFS;
        if (!G_CrowdGroundProveHullLeg(self, start, request->liveGoal, end)) {G_CrowdGroundNoPath(job); return;}
        VectorCopy(request->liveGoal, job->result.points[job->result.count - 1]);
        VectorCopy(request->liveGoal, job->deliveredGoal); request->state = CGS_READY;
    }
}

static void G_CrowdGroundPump(void)
{
    while (crowdGroundOps < CGS_OPS && crowdGroundProofs < CGS_PROOFS) {
        qboolean active = qfalse;
        for (int slot = 0; slot < 2 && crowdGroundOps < CGS_OPS; ++slot) {
            crowdGroundJob_t *job = &crowdGroundJobs[slot];
            if (job->owner) {
                ++crowdGroundOps;
                if (!G_CrowdGroundRequestValid(job->owner - 1)) G_CrowdGroundRelease(job->owner - 1, CGS_FAILED);
                else if (crowdGroundRequests[job->owner - 1].state == CGS_ACTIVE &&
                    !job->duck && crowdGroundRequests[job->owner - 1].canDuck &&
                    level.time - job->startedAt >= CGS_STAND_MSEC)
                    G_CrowdGroundTryDuck(job);
            }
            if (!job->owner && crowdGroundHead && crowdGroundOps < CGS_OPS) {
                const int number = crowdGroundHead - 1;
                ++crowdGroundOps;
                if (!G_CrowdGroundRequestValid(number)) G_CrowdGroundRelease(number, CGS_FAILED);
                else {G_CrowdGroundUnqueue(number); G_CrowdGroundStartJob(slot, number);}
            }
            if (job->owner && crowdGroundRequests[job->owner - 1].state == CGS_ACTIVE) active = qtrue;
        }
        if (crowdGroundOps >= CGS_OPS) break;
        if (!active) {
            if (crowdGroundHead && (!crowdGroundJobs[0].owner || !crowdGroundJobs[1].owner)) continue;
            break;
        }
        qboolean worked = qfalse;
        for (int attempt = 0; attempt < 2; ++attempt) {
            const int slot = crowdGroundTurn; crowdGroundTurn ^= 1;
            crowdGroundJob_t *job = &crowdGroundJobs[slot];
            if (job->owner && crowdGroundRequests[job->owner - 1].state == CGS_ACTIVE) {
                const int cost = job->phase == CGS_GOAL || job->phase == CGS_NEIGHBOR ||
                    job->phase == CGS_SMOOTH || job->phase == CGS_DELIVER_GOAL ? CGS_LEG_PROOFS :
                    job->phase == CGS_POP || job->phase == CGS_RAW ? 0 : 1;
                if (crowdGroundProofs + cost > CGS_PROOFS) continue;
                ++crowdGroundOps; G_CrowdGroundWork(job); worked = qtrue; break;
            }
        }
        if (!worked) break;
    }
}

// Necessary mathematical reach of the bounded local planner. Native wall
// steering must not claim a distant strategic goal that this helper cannot
// search; normal authored graph recovery retains that movement request.
qboolean G_CrowdGroundGoalFits(const vec3_t origin, const vec3_t goal)
{
    if (!G_CrowdGroundFinitePoint(origin) || !G_CrowdGroundFinitePoint(goal)) return qfalse;
    double outsideSquared = 0;
    for (int k = 0; k < 2; ++k) {
        const float base = floorf(origin[k] / 16) * 16;
        const float lo = base - CGS_SPAN * 16, hi = base + CGS_SPAN * 16;
        const double outside = goal[k] < lo ? (double)lo - goal[k] :
            goal[k] > hi ? (double)goal[k] - hi : 0;
        outsideSquared += outside * outside;
    }
    // Retain a tiny squared-distance rounding allowance at the float
    // 48-unit boundary; no geometry or goal-admission rule is relaxed.
    return outsideSquared <= 48.0 * 48.0 + .001;
}

static int G_CrowdGroundSearchStep(gentity_t *self, const vec3_t goal, crowdGroundPath_t *out)
{
    G_CrowdGroundClock();
    if (out) out->count = 0;
    if (!out || !G_CrowdGroundEligible(self) || !G_CrowdGroundFinitePoint(goal) ||
        !G_CrowdGroundFinitePoint(self->client->ps.origin)) {
        G_CrowdGroundSearchCancel(self); return CROWD_GROUND_FAILED;
    }
    const int number = self->s.number;
    crowdGroundRequest_t *request = &crowdGroundRequests[number];
    if (request->state && (request->state == CGS_FAILED || !G_CrowdGroundRequestValid(number) ||
        DistanceSquared(goal, request->goal) > 16 * 16)) {
        G_CrowdGroundSearchCancel(self); return CROWD_GROUND_FAILED;
    }
    if (!request->state) {
        // Every searched cell lies in the existing world-aligned +/-320 XY
        // box. Only cells within 48 XY units may prove the original goal.
        // Reject impossible new jobs before they can queue or hold movement.
        // This is a necessary bound, not a path proof or a clamped goal.
        if (!G_CrowdGroundGoalFits(self->client->ps.origin, goal)) return CROWD_GROUND_FAILED;
        request->client = self->client; request->npc = self->NPC;
        request->npcGoal = self->NPC ? self->NPC->goalEntity : NULL;
        request->generation = self->s.userInt2;
        request->spawn = self->client->ps.persistant[PERS_SPAWN_COUNT]; request->mask = self->clipmask;
        request->canDuck = G_CrowdGroundCanDuck(self);
        request->standHeight = self->client->ps.standheight;
        request->crouchHeight = self->client->ps.crouchheight;
        VectorCopy(self->client->ps.origin, request->origin); VectorCopy(goal, request->goal);
        VectorCopy(self->r.mins, request->mins); VectorCopy(self->r.maxs, request->maxs);
        request->state = CGS_QUEUED; request->queuedAt = level.time;
        request->previous = crowdGroundTail;
        if (crowdGroundTail) crowdGroundRequests[crowdGroundTail - 1].next = number + 1;
        else crowdGroundHead = number + 1;
        crowdGroundTail = number + 1;
    }
    request->touchedAt = level.time; VectorCopy(goal, request->liveGoal);
    if (request->state == CGS_READY) {
        crowdGroundJob_t *job = &crowdGroundJobs[request->job - 1];
        if (DistanceSquared(job->deliveredOrigin, self->client->ps.origin) > .0001f ||
            DistanceSquared(job->deliveredGoal, goal) > .0001f) {
            request->state = CGS_ACTIVE; job->phase = CGS_DELIVER_ENTRY;
        }
    }
    G_CrowdGroundPump();
    if (request->state == CGS_READY) {
        crowdGroundJob_t *job = &crowdGroundJobs[request->job - 1];
        // Pump may have finished an entry proof staged in an earlier frame.
        // The allowed request drift is not proof from this exact live origin.
        if (DistanceSquared(job->deliveredOrigin, self->client->ps.origin) > .0001f ||
            DistanceSquared(job->deliveredGoal, goal) > .0001f) {
            request->state = CGS_ACTIVE; job->phase = CGS_DELIVER_ENTRY;
            return CROWD_GROUND_PENDING;
        }
        *out = job->result;
        G_CrowdGroundSearchCancel(self); return CROWD_GROUND_READY;
    }
    if (request->state == CGS_FAILED) {
        G_CrowdGroundSearchCancel(self); return CROWD_GROUND_FAILED;
    }
    return CROWD_GROUND_PENDING;
}

/* Query only the two currently executing jobs. A pending queue ticket never
 * owns a movement command. This does not refresh the heartbeat, pump work,
 * or renew the original queue/job deadline. The caller must independently
 * prove that ordinary input can safely brake before using this result. */
static qboolean G_CrowdGroundSearchActive(gentity_t *self, const vec3_t goal)
{
    G_CrowdGroundClock();
    if (!self || self->s.number < 0 || self->s.number >= ENTITYNUM_WORLD ||
        self != &g_entities[self->s.number]) return qfalse;
    const int number = self->s.number;
    crowdGroundRequest_t *request = &crowdGroundRequests[number];
    if (request->state != CGS_ACTIVE || request->job < 1 || request->job > 2 ||
        crowdGroundJobs[request->job - 1].owner != number + 1) return qfalse;
    if (!G_CrowdGroundFinitePoint(goal) || !G_CrowdGroundRequestValid(number) ||
        DistanceSquared(goal, request->goal) > 16 * 16) {
        G_CrowdGroundRelease(number, CGS_FAILED);
        return qfalse;
    }
    return qtrue;
}

/* Private ground recovery for an actor whose ordinary route has made no
 * physical progress. Strategic destinations, collision contents and actor
 * transforms remain owned by the original AI and Pmove. */
#define CROWD_GROUND_HINTS 24
typedef struct {
    int until, count, clipmask;
    qboolean duck;
    vec3_t goal, mins, maxs, points[16];
} crowdGroundHint_t;
static crowdGroundHint_t crowdGroundHints[CROWD_GROUND_HINTS];
static int crowdGroundHintNext, crowdGroundHintSerial, crowdGroundHintMapTime, crowdGroundHintLastTime;
static int crowdGroundEntryTime, crowdGroundEntryProofs, crowdGroundEntryOps;
static int crowdGroundCheckedHead, crowdGroundCheckedTime;
typedef struct {
    gclient_t *client;
    gNPC_t *npc;
    int previous, next, queued, touchedAt, generation, spawn;
} crowdGroundProofTicket_t;
static crowdGroundProofTicket_t crowdGroundProofTickets[MAX_GENTITIES];
static int crowdGroundProofHead, crowdGroundProofTail;

static void G_CrowdGroundHintReset(void)
{
    if (crowdGroundHintMapTime != level.startTime || level.time < crowdGroundHintLastTime) {
        memset(crowdGroundHints, 0, sizeof(crowdGroundHints));
        crowdGroundHintNext = 0;
        ++crowdGroundHintSerial;
        crowdGroundHintMapTime = level.startTime;
        crowdGroundEntryTime = crowdGroundCheckedTime = -1;
        crowdGroundCheckedHead = 0;
        memset(crowdGroundProofTickets, 0, sizeof(crowdGroundProofTickets));
        crowdGroundProofHead = crowdGroundProofTail = 0;
    }
    crowdGroundHintLastTime = level.time;
}

static void G_CrowdGroundProofCancel(int number)
{
    crowdGroundProofTicket_t *ticket = &crowdGroundProofTickets[number];
    if (!ticket->queued) return;
    if (ticket->previous) crowdGroundProofTickets[ticket->previous - 1].next = ticket->next;
    else crowdGroundProofHead = ticket->next;
    if (ticket->next) crowdGroundProofTickets[ticket->next - 1].previous = ticket->previous;
    else crowdGroundProofTail = ticket->previous;
    memset(ticket, 0, sizeof(*ticket));
    crowdGroundCheckedHead = 0;
}

/* Searches have their own bounded FIFO. The follower's extra geometry work
 * also has a FIFO, so repeated early actor updates cannot monopolize its
 * eight raw proof units. Robust legs reserve four units, seed entries two. */
static qboolean G_CrowdGroundEntryBudget(gentity_t *self, int count)
{
    if (crowdGroundEntryTime != level.time) {
        crowdGroundEntryTime = level.time;
        crowdGroundEntryProofs = crowdGroundEntryOps = 0;
        crowdGroundCheckedHead = 0;
    }
    crowdGroundProofTicket_t *ticket = &crowdGroundProofTickets[self->s.number];
    if (ticket->queued && (ticket->client != self->client || ticket->npc != self->NPC ||
        ticket->generation != self->s.userInt2 ||
        ticket->spawn != self->client->ps.persistant[PERS_SPAWN_COUNT]))
        G_CrowdGroundProofCancel(self->s.number);
    if (!ticket->queued) {
        ticket->client = self->client;
        ticket->npc = self->NPC;
        ticket->generation = self->s.userInt2;
        ticket->spawn = self->client->ps.persistant[PERS_SPAWN_COUNT];
        ticket->previous = crowdGroundProofTail;
        if (crowdGroundProofTail) crowdGroundProofTickets[crowdGroundProofTail - 1].next = self->s.number + 1;
        else crowdGroundProofHead = self->s.number + 1;
        crowdGroundProofTail = self->s.number + 1;
        ticket->queued = qtrue;
    }
    ticket->touchedAt = level.time;
    if (crowdGroundEntryProofs + count > 8) return qfalse;
    while (crowdGroundProofHead) {
        if (crowdGroundCheckedHead == crowdGroundProofHead && crowdGroundCheckedTime == level.time)
            break;
        if (crowdGroundEntryOps >= 64) return qfalse;
        ++crowdGroundEntryOps;
        const int number = crowdGroundProofHead - 1;
        const crowdGroundProofTicket_t *first = &crowdGroundProofTickets[number];
        gentity_t *actor = &g_entities[number];
        if (level.time - first->touchedAt <= 500 && G_CrowdGroundEligible(actor) &&
            actor->client == first->client && actor->NPC == first->npc &&
            actor->s.userInt2 == first->generation &&
            actor->client->ps.persistant[PERS_SPAWN_COUNT] == first->spawn) {
            crowdGroundCheckedHead = crowdGroundProofHead;
            crowdGroundCheckedTime = level.time;
            break;
        }
        G_CrowdGroundProofCancel(number);
    }
    if (crowdGroundProofHead != self->s.number + 1 || crowdGroundEntryProofs + count > 8)
        return qfalse;
    G_CrowdGroundProofCancel(self->s.number);
    crowdGroundEntryProofs += count;
    return qtrue;
}

static qboolean G_CrowdGroundOwnsMove(gentity_t *self, crowdAvoid_t *state)
{
    return G_CrowdGroundEligible(self) && self->client->pers.cmd.upmove <= 0 &&
        !(self->client->ps.pm_time > 0 && (self->client->ps.pm_flags &
            (PMF_TIME_KNOCKBACK | PMF_TIME_NOFRICTION | PMF_TIME_WATERJUMP))) &&
        state->requestUntil <= level.time && !state->requestPriority && !state->mergeOwner;
}

static qboolean G_CrowdGroundBoundsMatch(gentity_t *self, const crowdAvoid_t *state)
{
    if ((state->groundDuck && !G_CrowdGroundCanDuck(self)) ||
        self->clipmask != state->groundMask || !VectorCompare(self->r.mins, state->groundMins) ||
        self->r.maxs[0] != state->groundMaxs[0] || self->r.maxs[1] != state->groundMaxs[1] ||
        self->client->ps.standheight != state->groundStandHeight ||
        self->client->ps.crouchheight != state->groundCrouchHeight) return qfalse;
    if (self->r.maxs[2] == state->groundMaxs[2]) return qtrue;
    return G_CrowdGroundCanDuck(self) &&
        (self->r.maxs[2] == state->groundStandHeight || self->r.maxs[2] == state->groundCrouchHeight);
}

static qboolean G_CrowdGroundStanceReady(gentity_t *self, const crowdAvoid_t *state)
{
    if (!VectorCompare(self->r.mins, state->groundMins) || !VectorCompare(self->r.maxs, state->groundMaxs))
        return qfalse;
    return !state->groundDuck || (self->client->ps.pm_flags & PMF_DUCKED);
}

/* A budget wait is not a failed physical attempt. Discount only that wait
 * from the short no-progress clock; the hard route deadline never changes. */
static qboolean G_CrowdGroundFollowBudget(gentity_t *self, crowdAvoid_t *state, int count)
{
    if (!G_CrowdGroundEntryBudget(self, count)) {
        if (!state->groundProofWaitAt) state->groundProofWaitAt = level.time;
        return qfalse;
    }
    if (state->groundProofWaitAt) {
        const int accounted = state->groundProofWaitAt > state->groundProgressTime ?
            state->groundProofWaitAt : state->groundProgressTime;
        if (level.time > accounted) state->groundProgressTime += level.time - accounted;
        state->groundProofWaitAt = 0;
    }
    return qtrue;
}

static void G_CrowdGroundEnd(gentity_t *self, crowdAvoid_t *state, int retry)
{
    state->groundCount = state->groundIndex = state->groundSearchActive = 0;
    state->groundRepairUntil = 0;
    G_CrowdGroundProofCancel(self->s.number);
    state->groundUntil = state->groundCommandTime = state->groundProofWaitAt = 0;
    state->groundBraked = state->groundRecheck = state->groundHolding = 0;
    state->groundRetryAfter = level.time + retry + (self->s.number * 19 & 127);
    state->groundHintSerial = -1;
    state->kind = CROWD_NONE;
    state->nextProbe = 0;
    G_CrowdGroundSearchCancel(self);
}

/* A live leg can become invalid when normal Pmove takes a step onto a
 * different support plane. Discard that leg and allow one fresh bounded
 * search from the live pose, inside the original path's hard deadline. */
static qboolean G_CrowdGroundBeginRepair(gentity_t *self, crowdAvoid_t *state)
{
    if (!state->groundCount || state->groundRepairUntil || state->groundUntil <= level.time ||
        !G_CrowdGroundOwnsMove(self, state) || !G_CrowdGroundBoundsMatch(self, state) ||
        !VectorCompare(state->groundObservedGoal, state->groundGoal) ||
        (self->NPC && self->NPC->goalEntity != state->groundNpcGoal)) return qfalse;
    const int until = state->groundUntil;
    G_CrowdGroundEnd(self, state, 0);
    state->groundRepairUntil = until;
    state->groundRetryAfter = 0;
    return qtrue;
}

/* Posture continuity alone never owns horizontal motion or starts crouching.
 * A queued repair keeps ordinary AI movement; only its ACTIVE search may
 * request a separately supported brake. Script/ability ownership wins. */
qboolean G_CrowdGroundKeepDuck(gentity_t *self)
{
    if (!self || !self->client || self->s.number < 0 || self->s.number >= MAX_GENTITIES)
        return qfalse;
    crowdAvoid_t *state = G_CrowdState(self);
    return state->groundRepairUntil > level.time && !state->groundCount && state->groundDuck &&
        (self->client->ps.pm_flags & PMF_DUCKED) && state->groundMoveTime == level.time &&
        DistanceSquared(state->groundMoveOrigin, self->client->ps.origin) < .0001f &&
        G_CrowdGroundOwnsMove(self, state) && G_CrowdGroundBoundsMatch(self, state) &&
        G_CrowdGroundStanceReady(self, state) &&
        VectorCompare(state->groundObservedGoal, state->groundGoal) &&
        (!self->NPC || self->NPC->goalEntity == state->groundNpcGoal);
}

static void G_CrowdGroundStopHolding(crowdAvoid_t *state)
{
    if (!state->groundHolding) return;
    state->groundHolding = 0;
    state->groundCommandTime = 0;
    state->groundBraked = 0;
    state->kind = CROWD_NONE;
    state->nextProbe = 0;
}

/* Only a real ACTIVE job can request this ordinary brake. The two-slot
 * search limit bounds simultaneous holders; queued actors keep normal AI.
 * Prove stopping support for current physical momentum, never zero velocity. */
static qboolean G_CrowdGroundCanHold(gentity_t *self)
{
    vec3_t drift;
    VectorCopy(self->client->ps.velocity, drift);
    drift[2] = 0;
    const float speed = VectorNormalize(drift);
    if (speed < 1) return qtrue;
    // The shared caller has no final usercmd/fixed-step interval. Pmove can
    // consume up to one second; prove that conservative stopping horizon.
    const float support = fmaxf(24, 12 + speed * (1.0f + 1.0f / 6.0f));
    return support <= 192 && G_CheckGroundPath(self, drift, support, STEPSIZE * 2);
}

/* A native wall/body recovery can shuffle around one obstruction without
 * ever becoming literally stationary. Only a bounded physical out-and-back
 * with no meaningful best goal-distance gain qualifies this second trigger.
 * Steady detours, moving queues and deliberately idle actors do not qualify. */
static void G_CrowdGroundObserveOscillation(gentity_t *self, crowdAvoid_t *state,
    const vec3_t goal, qboolean gap)
{
    if (state->groundCount || state->groundHolding) {
        state->groundOscStarted = state->groundBodyTime = 0;
        return;
    }
    const float goalDistance = Distance(self->client->ps.origin, goal);
    const float radius = Distance(self->client->ps.origin, state->groundOscOrigin);
    if (!state->groundOscStarted || gap || !VectorCompare(goal, state->groundObservedGoal) ||
        radius > 64 || goalDistance < state->groundOscBestDistance - 8) {
        state->groundOscStarted = level.time;
        state->groundBodyTime = 0;
        state->groundOscReturned = 0;
        state->groundOscBestDistance = goalDistance;
        state->groundOscMaxDistance = 0;
        VectorCopy(self->client->ps.origin, state->groundOscOrigin);
        VectorCopy(self->client->ps.origin, state->groundOscAway);
        return;
    }
    if (radius > state->groundOscMaxDistance) {
        state->groundOscMaxDistance = radius;
        VectorCopy(self->client->ps.origin, state->groundOscAway);
    }
    if (state->groundOscMaxDistance >= 16 && radius <= state->groundOscMaxDistance - 16) {
        vec3_t outward, returning;
        VectorSubtract(state->groundOscAway, state->groundOscOrigin, outward);
        VectorSubtract(self->client->ps.origin, state->groundOscAway, returning);
        if (DotProduct(outward, returning) <= -16 * state->groundOscMaxDistance)
            state->groundOscReturned = qtrue;
    }
}

static qboolean G_CrowdGroundObserve(gentity_t *self, crowdAvoid_t *state,
    const vec3_t desired, const vec3_t goal)
{
    const qboolean moving = desired[0] != 0 || desired[1] != 0;
    if (!moving && state->groundMoveTime == level.time &&
        DistanceSquared(state->groundMoveOrigin, self->client->ps.origin) < .0001f)
        return qtrue;
    if (!moving || !G_CrowdGroundOwnsMove(self, state)) {
        G_CrowdGroundStopHolding(state);
        if (state->groundCount || state->groundRepairUntil) G_CrowdGroundEnd(self, state, 500);
        else G_CrowdGroundSearchCancel(self);
        state->groundSearchActive = 0;
        G_CrowdGroundProofCancel(self->s.number);
        state->groundStillSince = state->groundOscStarted = state->groundBodyTime = 0;
        state->groundMoveTime = 0;
        return qfalse;
    }
    state->groundMoveTime = level.time;
    VectorCopy(desired, state->groundIntent);
    state->groundIntent[2] = 0;
    VectorNormalize(state->groundIntent);
    VectorCopy(self->client->ps.origin, state->groundMoveOrigin);
    const qboolean changedGoal = DistanceSquared(goal, state->groundObservedGoal) > 16 * 16 ||
        (state->groundRepairUntil && !VectorCompare(goal, state->groundGoal));
    const qboolean gap = level.time - state->groundSampleTime > 500;
    G_CrowdGroundObserveOscillation(self, state, goal, gap);
    if (changedGoal || gap) {
        G_CrowdGroundStopHolding(state);
        if (state->groundCount || state->groundRepairUntil) G_CrowdGroundEnd(self, state, 500);
        else G_CrowdGroundSearchCancel(self);
        state->groundHintSerial = -1;
        state->groundDirectCheck = state->groundSearchActive = 0;
        G_CrowdGroundProofCancel(self->s.number);
    }
    if (!state->groundStillSince || changedGoal || gap ||
        DistanceSquared(self->client->ps.origin, state->groundStillOrigin) >= 8 * 8) {
        state->groundStillSince = level.time;
        VectorCopy(self->client->ps.origin, state->groundStillOrigin);
        // The literal-stall anchor predates a live repair request. Keep
        // updating that physical observation, but let the helper validate
        // the repair's actual fresh request origin, goal and fixed lease.
        // It still fails on its own 8-unit drift bound; no new job is made.
        if (!state->groundCount && !(state->groundRepairUntil && state->groundSearchActive)) {
            G_CrowdGroundStopHolding(state);
            G_CrowdGroundSearchCancel(self);
            state->groundSearchActive = state->groundDirectCheck = 0;
            state->groundHintSerial = -1;
            G_CrowdGroundProofCancel(self->s.number);
        }
    }
    state->groundSampleTime = level.time;
    VectorCopy(goal, state->groundObservedGoal);
    return qtrue;
}

static void G_CrowdGroundPublish(gentity_t *self, const vec3_t goal,
    const crowdGroundPath_t *path)
{
    if (path->count < 1 || path->count > 16) return;
    int index = crowdGroundHintNext;
    for (int i = 0; i < CROWD_GROUND_HINTS; ++i) {
        const crowdGroundHint_t *hint = &crowdGroundHints[i];
        if (hint->until > level.time && hint->clipmask == self->clipmask && hint->duck == path->duck &&
            VectorCompare(hint->mins, path->mins) && VectorCompare(hint->maxs, path->maxs) &&
            DistanceSquared(hint->goal, goal) < 1 &&
            DistanceSquared(hint->points[0], path->points[0]) < 32 * 32) {
            index = i;
            break;
        }
    }
    crowdGroundHint_t *hint = &crowdGroundHints[index];
    hint->until = level.time + 20000;
    hint->count = path->count;
    hint->duck = path->duck;
    hint->clipmask = self->clipmask;
    VectorCopy(goal, hint->goal);
    VectorCopy(path->mins, hint->mins);
    VectorCopy(path->maxs, hint->maxs);
    for (int i = 0; i < path->count; ++i) VectorCopy(path->points[i], hint->points[i]);
    crowdGroundHintNext = (index + 1) % CROWD_GROUND_HINTS;
    ++crowdGroundHintSerial;
}

/* A shared route may be followed by a physically blocked, compatible actor.
 * It is not a request to change an idle NPC's goal or to move a human. */
static qboolean G_CrowdGroundInitialBody(gentity_t *self, const vec3_t point,
    const vec3_t goal, qboolean duck, qboolean repairing, qboolean *coordinated)
{
    vec3_t direction, end;
    VectorSubtract(point, self->client->ps.origin, direction);
    direction[2] = 0;
    const float distance = VectorNormalize(direction);
    VectorMA(self->client->ps.origin, fminf(24, distance), direction, end);
    trace_t trace;
    gentity_t query;
    if (!G_CrowdGroundPlanHull(self, duck, &query)) return qfalse;
    G_TraceWalkableSlope(&query, self->client->ps.origin, end,
        self->clipmask | CONTENTS_BODY | CONTENTS_BOTCLIP, &trace);
    *coordinated = qfalse;
    if (!trace.startsolid && !trace.allsolid && trace.fraction >= 1) return qtrue;
    if (trace.entityNum < 0 || trace.entityNum >= ENTITYNUM_WORLD) return qfalse;
    gentity_t *other = &g_entities[trace.entityNum];
    if (!G_CrowdWalker(other)) return qfalse;
    crowdAvoid_t *front = G_CrowdState(other);
    if (!G_CrowdGroundOwnsMove(other, front)) return qfalse;
    // Preserve a fresh repaired path behind its compatible predecessor.
    // This does not change ordinary/hint admission into a moving queue;
    // actual bodies still arbitrate every executed repaired stride.
    if (repairing && front->groundCount && front->groundUntil > level.time &&
        G_CrowdGroundBoundsMatch(other, front) &&
        (!other->NPC || other->NPC->goalEntity == front->groundNpcGoal) &&
        level.time - front->groundSampleTime <= 500 &&
        front->groundMoveTime >= level.time - 500 &&
        VectorLengthSquared(front->groundIntent) >= .001f &&
        VectorCompare(front->groundGoal, goal) && VectorCompare(front->groundObservedGoal, goal))
        return qtrue;
    if (front->groundStillSince && level.time - front->groundStillSince >= 1000 &&
        level.time - front->groundSampleTime <= 500 &&
        DistanceSquared(front->groundObservedGoal, goal) < 16 * 16 &&
        front->groundMoveTime >= level.time - 500) {
        *coordinated = !front->groundCount;
        return qtrue;
    }
    // The existing idle-yield mechanism owns this short physical clearance.
    return VectorLengthSquared(front->desired) < .001f;
}

static qboolean G_CrowdGroundAdopt(gentity_t *self, crowdAvoid_t *state,
    const vec3_t goal, const crowdGroundPath_t *path, qboolean exactFirst)
{
    if (path->count < 1 || path->count > 16 ||
        (state->groundRepairUntil && state->groundRepairUntil <= level.time)) return qfalse;
    qboolean coordinated;
    if (!G_CrowdGroundInitialBody(self, path->points[0], goal, path->duck,
        state->groundRepairUntil > level.time, &coordinated)) return qfalse;
    for (int i = 0; i < path->count; ++i) VectorCopy(path->points[i], state->groundPath[i]);
    state->groundCount = path->count;
    state->groundSearchActive = 0;
    G_CrowdGroundProofCancel(self->s.number);
    state->groundIndex = 0;
    state->groundExactFirst = exactFirst;
    state->groundDuck = path->duck;
    state->groundStandHeight = self->client->ps.standheight;
    state->groundCrouchHeight = self->client->ps.crouchheight;
    state->groundProofWaitAt = 0;
    state->groundBraked = state->groundRecheck = state->groundHolding = 0;
    state->groundMask = self->clipmask;
    state->groundNpcGoal = self->NPC ? self->NPC->goalEntity : NULL;
    VectorCopy(path->mins, state->groundMins);
    VectorCopy(path->maxs, state->groundMaxs);
    state->groundUntil = state->groundRepairUntil ? state->groundRepairUntil : level.time + 15000;
    state->groundProgressTime = level.time;
    state->groundBestDistance = Distance(self->client->ps.origin, path->points[0]);
    state->groundJoinUntil = coordinated ? level.time + 250 : 0;
    state->groundCheckAt = 0;
    VectorCopy(goal, state->groundGoal);
    VectorCopy(self->client->ps.origin, state->groundSegmentOrigin);
    VectorCopy(self->client->ps.origin, state->groundVerifiedOrigin);
    state->kind = CROWD_NONE;
    state->nextProbe = state->retryAfter = state->waitStarted = 0;
    G_CrowdGroundSearchCancel(self);
    return qtrue;
}

/* Join a retained route using the same planning footprint. A flush-wall
 * origin first makes a short exact-hull seed escape to a robust world cell.
 * The helper charges that exceptional entry as two geometry proofs. */
static int G_CrowdGroundHint(gentity_t *self, crowdAvoid_t *state, const vec3_t goal)
{
    if (state->groundHintSerial != crowdGroundHintSerial) {
        state->groundHintSerial = crowdGroundHintSerial;
        state->groundHintIndex = 0;
        state->groundHintPoint = 15;
        state->groundHintSeed = -1;
    }
    for (int operations = 0; operations < 32 && state->groundHintIndex < CROWD_GROUND_HINTS; ++operations) {
        crowdGroundHint_t *hint = &crowdGroundHints[state->groundHintIndex];
        if (hint->until <= level.time || hint->clipmask != self->clipmask ||
            (hint->duck && !G_CrowdGroundCanDuck(self)) || !VectorCompare(hint->goal, goal)) {
            ++state->groundHintIndex;
            state->groundHintPoint = 15;
            state->groundHintSeed = -1;
            continue;
        }
        gentity_t query;
        if (!G_CrowdGroundPlanHull(self, hint->duck, &query) ||
            !VectorCompare(hint->mins, query.r.mins) || !VectorCompare(hint->maxs, query.r.maxs)) {
            ++state->groundHintIndex;
            state->groundHintPoint = 15;
            state->groundHintSeed = -1;
            continue;
        }
        if (state->groundHintPoint >= hint->count) state->groundHintPoint = hint->count - 1;
        if (state->groundHintPoint < 0) {
            ++state->groundHintIndex;
            state->groundHintPoint = 15;
            state->groundHintSeed = -1;
            continue;
        }
        const int point = state->groundHintPoint;
        if (DistanceSquared(self->client->ps.origin, hint->points[point]) > 192 * 192) {
            --state->groundHintPoint;
            state->groundHintSeed = -1;
            continue;
        }
        vec3_t entry, actual;
        qboolean firstExact = qfalse, proved = qfalse;
        if (state->groundHintSeed < 0) {
            if (!G_CrowdGroundEntryBudget(self, CGS_LEG_PROOFS)) return -1;
            proved = G_CrowdGroundProveLeg(self, self->client->ps.origin, hint->points[point], hint->duck, actual);
            state->groundHintSeed = 0;
        } else {
            if (!G_CrowdGroundEntryBudget(self, CGS_ENTRY_PROOFS + CGS_LEG_PROOFS)) return -1;
            const int seed = state->groundHintSeed++;
            VectorSet(entry,
                floorf(self->client->ps.origin[0] / 16) * 16 + (seed & 1) * 16,
                floorf(self->client->ps.origin[1] / 16) * 16 + (seed >> 1) * 16,
                self->client->ps.origin[2]);
            firstExact = qtrue;
            if (G_CrowdGroundProveEntry(self, self->client->ps.origin, entry, hint->duck, actual)) {
                VectorCopy(actual, entry);
                proved = G_CrowdGroundProveLeg(self, entry, hint->points[point], hint->duck, actual);
            }
        }
        if (proved) {
            crowdGroundPath_t path;
            path.count = 0;
            path.duck = hint->duck;
            VectorCopy(hint->mins, path.mins);
            VectorCopy(hint->maxs, path.maxs);
            if (firstExact) {
                VectorCopy(entry, path.points[path.count]);
                ++path.count;
            }
            if (hint->count - point + path.count <= 16) {
                for (int i = point; i < hint->count; ++i) {
                    VectorCopy(hint->points[i], path.points[path.count]);
                    ++path.count;
                }
                if (G_CrowdGroundAdopt(self, state, goal, &path, firstExact)) return 1;
            }
        }
        if (state->groundHintSeed >= 4) {
            --state->groundHintPoint;
            state->groundHintSeed = -1;
        }
        // One optional hint proof per caller; its pending search still runs.
        return 0;
    }
    return 0;
}

/* This is deliberately separate from route search: body-only waiting behind
 * an otherwise straight walkable route must not reorganize a valid file. */
static qboolean G_CrowdGroundDirect(gentity_t *self, const vec3_t goal)
{
    vec3_t dir, end;
    VectorSubtract(goal, self->client->ps.origin, dir);
    dir[2] = 0;
    const float distance = VectorNormalize(dir);
    // A distant goal is not evidence that the next stretch is blocked.
    // Keep an ordinary body-only queue on its existing walkable approach;
    // the bounded planner only owns a local world/floor obstruction.
    const float reach = fminf(distance, 192);
    if (!G_FindGroundPathAt(self, self->client->ps.origin, dir, reach,
        STEPSIZE * 2, end)) return qfalse;
    return distance > 192 || fabsf(end[2] - goal[2]) <= 1;
}

static qboolean G_CrowdGroundDirection(gentity_t *self, const vec3_t desired,
    const vec3_t goal, vec3_t direction, qboolean *brake)
{
    *brake = qfalse;
    if (!self || !self->client || self->s.number < 0 || self->s.number >= MAX_GENTITIES)
        return qfalse;
    crowdAvoid_t *state = G_CrowdState(self);
    G_CrowdGroundHintReset();
    if (state->groundRepairUntil && (state->groundRepairUntil <= level.time ||
        !G_CrowdGroundOwnsMove(self, state) || !G_CrowdGroundBoundsMatch(self, state) ||
        (self->NPC && self->NPC->goalEntity != state->groundNpcGoal)))
        G_CrowdGroundEnd(self, state, 500);
    if (state->groundHolding && (!G_CrowdGroundOwnsMove(self, state) ||
        !G_CrowdGroundSearchActive(self, state->groundObservedGoal)))
        G_CrowdGroundStopHolding(state);
    // Ownership, footprint and lease changes precede every duplicate/cache
    // return. An idle consumer cannot preserve a now-invalid active plan.
    if (state->groundCount && (state->groundUntil <= level.time ||
        !G_CrowdGroundOwnsMove(self, state) || !G_CrowdGroundBoundsMatch(self, state) ||
        (self->NPC && self->NPC->goalEntity != state->groundNpcGoal)))
        G_CrowdGroundEnd(self, state, 500);
    if (!(desired[0] || desired[1]) && state->groundMoveTime == level.time &&
        (state->groundCount || state->groundHolding) && state->groundCommandTime == level.time &&
        DistanceSquared(state->groundMoveOrigin, self->client->ps.origin) < .0001f &&
        G_CrowdGroundOwnsMove(self, state)) {
        VectorCopy(state->groundCommand, direction);
        *brake = VectorLengthSquared(direction) < .0001f;
        return qtrue;
    }
    // The later idle NPC consumer does not replace a queued repair's real
    // observed goal with its zero-intent, current-origin pseudo-goal.
    if (!(desired[0] || desired[1]) && state->groundRepairUntil && !state->groundCount &&
        !state->groundHolding && state->groundMoveTime == level.time &&
        DistanceSquared(state->groundMoveOrigin, self->client->ps.origin) < .0001f)
        return qfalse;
    if (!G_CrowdGroundObserve(self, state, desired, goal)) return qfalse;
    if (state->groundCount && (state->groundUntil <= level.time ||
        !G_CrowdGroundBoundsMatch(self, state) ||
        (self->NPC && self->NPC->goalEntity != state->groundNpcGoal) ||
        DistanceSquared(state->groundGoal, goal) > 16 * 16 ||
        (level.time - state->groundProgressTime > 3000 && !state->groundProofWaitAt)))
        G_CrowdGroundEnd(self, state, 1000);
    if (!state->groundCount) {
        const qboolean repair = state->groundRepairUntil > level.time;
        // Reaching the ordinary no-search region ends a pending repair,
        // including its posture lease; no helper validation is skipped.
        if (repair && DistanceSquared(self->client->ps.origin, goal) < 24 * 24) {
            G_CrowdGroundEnd(self, state, 500);
            return qfalse;
        }
        // A changed support plane permits one fresh search, not a brake
        // before queue ownership. Keep native horizontal movement until a
        // low-momentum supported pose can bind the new entry. Otherwise an
        // ordinary step taken while braking can invalidate its fresh origin.
        if (repair && !state->groundSearchActive &&
            (self->client->ps.velocity[0] * self->client->ps.velocity[0] +
             self->client->ps.velocity[1] * self->client->ps.velocity[1] >= 10 * 10 ||
             !G_CrowdGroundCanHold(self))) return qfalse;
        const qboolean stationary = state->groundStillSince && level.time - state->groundStillSince >= 5000;
        const qboolean oscillating = state->groundOscStarted && state->groundOscReturned &&
            level.time - state->groundOscStarted >= 5000 &&
            state->groundBodyTime >= state->groundOscStarted &&
            level.time - state->groundBodyTime <= 1000;
        // Qualification starts one bounded request. Its accepted active
        // brake must not disqualify itself by clearing the oscillation window.
        if ((!state->groundSearchActive && !repair && !stationary && !oscillating) ||
            state->groundRetryAfter > level.time ||
            DistanceSquared(self->client->ps.origin, goal) < 24 * 24)
            return qfalse;
        if (!repair && !state->groundSearchActive && state->groundDirectCheck <= level.time) {
            if (!G_CrowdGroundEntryBudget(self, 1)) return qfalse;
            if (G_CrowdGroundDirect(self, goal)) {
                state->groundRetryAfter = level.time + 6000 + (self->s.number * 17 & 255);
                G_CrowdGroundSearchCancel(self);
                return qfalse;
            }
            state->groundDirectCheck = level.time + 6000;
        }
        // The rejected leg cannot return through its own published hint.
        // A repair always makes one fresh helper request from this live pose.
        const int hint = repair ? 0 : G_CrowdGroundHint(self, state, goal);
        if (hint != 1) {
            crowdGroundPath_t path;
            const int result = G_CrowdGroundSearchStep(self, goal, &path);
            state->groundSearchActive = result == CROWD_GROUND_PENDING;
            if (result == CROWD_GROUND_FAILED) {
                if (repair) {
                    G_CrowdGroundEnd(self, state, 1000);
                    return qfalse;
                }
                G_CrowdGroundStopHolding(state);
                state->groundRetryAfter = level.time + 3000 + (self->s.number * 17 & 255);
                return qfalse;
            }
            if (result != CROWD_GROUND_READY) {
                if (G_CrowdGroundSearchActive(self, goal) && G_CrowdGroundCanHold(self)) {
                    state->groundHolding = qtrue;
                    state->groundMoveCap = 0;
                    VectorClear(direction);
                    *brake = qtrue;
                    return qtrue;
                }
                G_CrowdGroundStopHolding(state);
                return qfalse;
            }
            G_CrowdGroundStopHolding(state);
            G_CrowdGroundPublish(self, goal, &path);
            if (!G_CrowdGroundAdopt(self, state, goal, &path, qtrue)) {
                if (repair) G_CrowdGroundEnd(self, state, 500);
                state->groundRetryAfter = level.time + 500;
                return qfalse;
            }
        }
    }
    if (!G_CrowdGroundStanceReady(self, state)) {
        VectorClear(direction);
        state->groundMoveCap = 0;
        *brake = qtrue;
        return qtrue;
    }
    vec3_t toPoint;
    VectorSubtract(state->groundPath[state->groundIndex], self->client->ps.origin, toPoint);
    toPoint[2] = 0;
    float remaining = VectorNormalize(toPoint);
    const float speed = sqrtf(self->client->ps.velocity[0] * self->client->ps.velocity[0] +
        self->client->ps.velocity[1] * self->client->ps.velocity[1]);
    if (remaining < state->groundBestDistance - 4) {
        state->groundBestDistance = remaining;
        state->groundProgressTime = level.time;
    }
    if (state->groundIndex == state->groundCount - 1 && remaining < 8 &&
        fabsf(self->client->ps.origin[2] - state->groundPath[state->groundIndex][2]) <= 2) {
        G_CrowdGroundEnd(self, state, 500);
        return qfalse;
    }
    // Radius only gates the proof. Actual-origin robust geometry and low
    // momentum decide the turn; a 2-unit-only threshold would strand actors
    // whose smallest integer movement command exceeds the remaining cap.
    if (remaining < 12 && speed < 10 && state->groundIndex + 1 < state->groundCount &&
        state->groundCheckAt <= level.time && G_CrowdGroundFollowBudget(self, state, CGS_LEG_PROOFS)) {
        state->groundCheckAt = level.time + 125;
        vec3_t endpoint;
        if (G_CrowdGroundProveLeg(self, self->client->ps.origin,
            state->groundPath[state->groundIndex + 1], state->groundDuck, endpoint)) {
            ++state->groundIndex;
            state->groundProgressTime = level.time;
            state->groundExactFirst = qfalse;
            VectorCopy(self->client->ps.origin, state->groundSegmentOrigin);
            VectorCopy(self->client->ps.origin, state->groundVerifiedOrigin);
            VectorSubtract(state->groundPath[state->groundIndex], self->client->ps.origin, toPoint);
            toPoint[2] = 0;
            remaining = VectorNormalize(toPoint);
            state->groundBestDistance = remaining;
            state->kind = CROWD_NONE;
            state->nextProbe = 0;
        }
    }
    // Re-prove after collision avoidance or inertia takes the actor off its
    // validated segment. Neither a static path nor its old start can excuse
    // a collision at the actor's current physical origin.
    vec3_t segment, offset;
    VectorSubtract(state->groundPath[state->groundIndex], state->groundSegmentOrigin, segment);
    segment[2] = 0;
    VectorNormalize(segment);
    VectorSubtract(self->client->ps.origin, state->groundSegmentOrigin, offset);
    offset[2] = 0;
    VectorMA(offset, -DotProduct(offset, segment), segment, offset);
    if ((state->groundRecheck || (VectorLengthSquared(offset) > .25f * .25f &&
        DistanceSquared(self->client->ps.origin, state->groundVerifiedOrigin) > .25f * .25f)) &&
        state->groundCheckAt <= level.time) {
        const int proofs = state->groundExactFirst ? CGS_ENTRY_PROOFS : CGS_LEG_PROOFS;
        if (!G_CrowdGroundFollowBudget(self, state, proofs)) {
            VectorClear(direction);
            state->groundMoveCap = 0;
            *brake = qtrue;
            return qtrue;
        }
        state->groundCheckAt = level.time + 125;
        vec3_t endpoint;
        const qboolean valid = state->groundExactFirst ?
            G_CrowdGroundProveEntry(self, self->client->ps.origin, state->groundPath[state->groundIndex], state->groundDuck, endpoint) :
            G_CrowdGroundProveLeg(self, self->client->ps.origin, state->groundPath[state->groundIndex], state->groundDuck, endpoint);
        if (!valid) {
            if (!G_CrowdGroundBeginRepair(self, state))
                G_CrowdGroundEnd(self, state, 500);
            return qfalse;
        }
        state->groundRecheck = 0;
        VectorCopy(self->client->ps.origin, state->groundVerifiedOrigin);
    }
    state->groundMoveCap = fminf(160, fmaxf(2, remaining * 4));
    if (state->groundJoinUntil > level.time || speed > state->groundMoveCap + 5 ||
        (remaining < 2 && state->groundIndex + 1 < state->groundCount)) {
        VectorClear(direction);
        state->groundMoveCap = 0;
        *brake = qtrue;
    } else VectorCopy(toPoint, direction);
    return qtrue;
}

qboolean G_CrowdGroundCommand(gentity_t *self, vec3_t direction, float *maxSpeed, qboolean *duck)
{
    if (!self || !self->client || self->s.number < 0 || self->s.number >= MAX_GENTITIES)
        return qfalse;
    crowdAvoid_t *state = G_CrowdState(self);
    if (state->groundCommandTime != level.time || !G_CrowdGroundOwnsMove(self, state) ||
        DistanceSquared(state->groundCommandOrigin, self->client->ps.origin) > .0001f)
        return qfalse;
    if (state->groundHolding) {
        if (!G_CrowdGroundSearchActive(self, state->groundObservedGoal) || !G_CrowdGroundCanHold(self))
            return qfalse;
        VectorClear(direction);
        *maxSpeed = 0;
        *duck = G_CrowdGroundKeepDuck(self);
        return qtrue;
    }
    if (!state->groundCount || state->groundUntil <= level.time ||
        !G_CrowdGroundBoundsMatch(self, state) ||
        (self->NPC && self->NPC->goalEntity != state->groundNpcGoal))
        return qfalse;
    VectorCopy(state->groundCommand, direction);
    *maxSpeed = state->groundMoveCap;
    *duck = state->groundDuck;
    return qtrue;
}

enum { CROWD_GROUND_STEP_UNSAFE, CROWD_GROUND_STEP_CLEAR, CROWD_GROUND_STEP_BODY };

/* The generic crowd lookahead deliberately covers 38..64 units, which can
 * reach beyond a short private segment and mistake its next corner/actor for
 * a blocker of this one. Inspect only the actual next stride here. Braking
 * support still covers real momentum and the accepted command speed. */
static int G_CrowdGroundStep(gentity_t *self, const vec3_t direction,
    const vec3_t point, float cap, int *blocker)
{
    *blocker = ENTITYNUM_NONE;
    vec3_t delta, end;
    VectorSubtract(point, self->client->ps.origin, delta);
    delta[2] = 0;
    const float reach = fminf(24, VectorLength(delta));
    VectorMA(self->client->ps.origin, reach, direction, end);
    trace_t trace;
    G_TraceWalkableSlope(self, self->client->ps.origin, end,
        self->clipmask | CONTENTS_BODY | CONTENTS_BOTCLIP, &trace);
    qboolean clear = !trace.startsolid && !trace.allsolid && trace.fraction >= 1;
    if (!clear && trace.entityNum == ENTITYNUM_WORLD && !(trace.contents & CONTENTS_BOTCLIP)) {
        trace_t obstruction;
        clear = G_FindCrowdStepWithTrace(self, direction, reach, STEPSIZE * 2, &obstruction);
        if (!clear && obstruction.entityNum >= 0 && obstruction.entityNum < ENTITYNUM_WORLD &&
            g_entities[obstruction.entityNum].client) trace = obstruction;
    }
    if (!clear) {
        if (trace.entityNum >= 0 && trace.entityNum < ENTITYNUM_WORLD &&
            g_entities[trace.entityNum].client) {
            *blocker = trace.entityNum;
            return CROWD_GROUND_STEP_BODY;
        }
        return CROWD_GROUND_STEP_UNSAFE;
    }
    const playerState_t *ps = &self->client->ps;
    const float dt = fminf(.2f, fmaxf(.001f, (level.time - ps->commandTime) * .001f));
    const float velocity = sqrtf(ps->velocity[0] * ps->velocity[0] + ps->velocity[1] * ps->velocity[1]);
    const float support = fmaxf(24, 12 + fmaxf(velocity, cap) * (dt + 1.0f / 6.0f));
    return support <= 192 && G_CheckGroundPath(self, direction, support, STEPSIZE * 2) ?
        CROWD_GROUND_STEP_CLEAR : CROWD_GROUND_STEP_UNSAFE;
}

/* Continue an already accepted idle shoulder clearance while this exact
 * actor still blocks the currently proved segment. Generic WAIT retry may
 * temporarily skip its request update, but must not strand the receiver
 * halfway across the lane. The original request epoch is never restarted. */
static void G_CrowdGroundRenewClearance(gentity_t *self, int number, const vec3_t flow)
{
    if (number < 0 || number >= ENTITYNUM_WORLD || number == self->s.number) return;
    gentity_t *other = &g_entities[number];
    if (!G_CrowdWalker(other) || other->client->passUntil > level.time ||
        other->client->passUsedUntil > level.time ||
        (other->NPC && trap_ICARUS_TaskIDPending(other, TID_MOVE_NAV))) return;
    crowdAvoid_t *request = G_CrowdState(other);
    if (!request->requestStarted || request->requestPriority != 0 || request->mergeOwner ||
        VectorLengthSquared(request->desired) >= .001f || DotProduct(request->requestFlow, flow) <= .9f)
        return;
    if (request->requestUntil <= level.time && VectorLengthSquared(other->client->ps.velocity) >= 25)
        return;
    G_CrowdRequestYield(other, flow, 0, self->client->ps.origin);
}

/* R26: a final-command watchdog for ordinary bot and owned SquadTeam
 * infantry. Native routing keeps full ownership of the goal, enemy, lift,
 * and scripted/special movement. Only a genuinely stalled ground actor can
 * receive a short, collision-checked walking escape. No teleport, collision
 * mask change, forced jump, or forced alteration of physical velocity. */
#define OBP_RECOVERY_STALL_MS 5000
#define OBP_RECOVERY_INTENT_MS 300
#define OBP_RECOVERY_PROGRESS 48.0f
#define OBP_RECOVERY_FOLLOW_MS 1600
#define OBP_RECOVERY_RETRY_MS 250
#define OBP_RECOVERY_PROBE_LIMIT 12
#define OBP_RECOVERY_COMMAND_LIMIT 24
static int obpRecoveryBudgetMap, obpRecoveryBudgetTime;
static int obpRecoveryProbes, obpRecoveryCommands;

static qboolean G_AIGroundRecoveryTarget(const gentity_t *self)
{
    if (!self || !self->client || self->s.number < 0 || self->s.number >= ENTITYNUM_WORLD ||
        self != &g_entities[self->s.number]) return qfalse;
    if (!self->NPC) return (self->r.svFlags & SVF_BOT) ? qtrue : qfalse;
    if (!G_IsSquadTeamClass(self->client->NPC_class)) return qfalse;
    const gentity_t *owner = self->client->leader;
    return owner && owner->inuse && owner->client && self->originalactivator == owner &&
        (owner->client->SquadTeam == self || owner->client->SquadTeam2 == self ||
         owner->client->SquadTeam3 == self);
}

static qboolean G_AIGroundRecoveryAllowed(gentity_t *self)
{
    if (!G_CrowdWalker(self)) return qfalse;
    const playerState_t *ps = &self->client->ps;
    if (ps->emplacedIndex || ps->fd.forceJumpCharge ||
        self->client->forced_forwardmove || self->client->forced_rightmove ||
        (self->watertype & CONTENTS_LADDER) ||
        (ps->legsTimer > 0 && ps->legsAnim >= BOTH_PAIN1 && ps->legsAnim <= BOTH_PAIN18) ||
        (ps->pm_time > 0 && (ps->pm_flags & (PMF_TIME_KNOCKBACK | PMF_TIME_NOFRICTION | PMF_TIME_WATERJUMP))) ||
        BG_InSpecialJump(ps->legsAnim) || BG_SaberInSpecial(ps->saberMove) ||
        BG_SaberInSpecialAttack(ps->legsAnim) ||
        (self->NPC && trap_ICARUS_TaskIDPending(self, TID_MOVE_NAV))) return qfalse;
    return qtrue;
}

static void G_AIGroundRecoveryReset(crowdAvoid_t *state)
{
    state->recoverySampleAt = state->recoverySince = state->recoveryIntentAt = 0;
    state->recoveryUntil = state->recoveryNextTry = 0;
    state->recoveryAttempt = state->recoveryJamAt = 0;
    state->recoveryDistance = 0;
}

void G_AIGroundRecoveryClear(gentity_t *self)
{
    if (G_AIGroundRecoveryTarget(self))
        G_AIGroundRecoveryReset(G_CrowdState(self));
}

void G_AIGroundRecoveryIntent(gentity_t *self, const vec3_t desired)
{
    if (!G_AIGroundRecoveryTarget(self)) return;
    crowdAvoid_t *state = G_CrowdState(self);
    /* Intent may be sampled at the beginning of NPC_MoveToGoal, before a
     * blocked graph lookup has returned zero. Do not confuse an inherited
     * zero command with a decision to stop following. An explicit idle
     * decision, however, must release this observation immediately. */
    vec3_t horizontal = {desired[0], desired[1], 0};
    if (!(VectorNormalize(horizontal) > 0.001f)) {
        /* A route that failed after requesting movement on this same
         * tick is not an idle decision. */
        if (state->recoveryIntentAt != level.time)
            state->recoveryIntentAt = 0;
        return;
    }
    state->recoveryIntentAt = level.time ? level.time : 1;
    VectorCopy(horizontal, state->recoveryIntent);
}

/* Physical progress is an envelope, not the distance travelled during one
 * frame: animation shuffling and oscillation inside 48 units do not reset
 * the five-second clock. Goal/waypoint changes never enter this function. */
static qboolean G_AIGroundRecoveryObserve(crowdAvoid_t *state, const vec3_t origin,
    int now, qboolean wantsMove)
{
    if (!wantsMove) {
        state->recoverySampleAt = state->recoverySince = state->recoveryUntil = 0;
        return qfalse;
    }
    if (!state->recoverySampleAt || now < state->recoverySampleAt ||
        now - state->recoverySampleAt > 500) {
        state->recoverySince = now ? now : 1;
        VectorCopy(origin, state->recoveryAnchor);
        state->recoveryUntil = 0;
    }
    state->recoverySampleAt = now ? now : 1;
    vec3_t delta;
    VectorSubtract(origin, state->recoveryAnchor, delta);
    if (delta[0]*delta[0] + delta[1]*delta[1] >= OBP_RECOVERY_PROGRESS*OBP_RECOVERY_PROGRESS ||
        fabsf(delta[2]) > 48.0f) {
        state->recoverySince = now ? now : 1;
        VectorCopy(origin, state->recoveryAnchor);
    }
    /* After escaping, a return to the same small area gets a different
     * shoulder/retreat, rather than re-running the unsuccessful first turn. */
    int timeout = OBP_RECOVERY_STALL_MS;
    if (state->recoveryJamAt && now - state->recoveryJamAt < 12000 &&
        DistanceSquared(origin, state->recoveryJam) < 40.0f*40.0f)
        timeout = 2500;
    return now - state->recoverySince >= timeout;
}

static void G_AIGroundRecoveryBudget(void)
{
    if (obpRecoveryBudgetMap != level.startTime || obpRecoveryBudgetTime != level.time) {
        obpRecoveryBudgetMap = level.startTime;
        obpRecoveryBudgetTime = level.time;
        obpRecoveryProbes = obpRecoveryCommands = 0;
    }
}

static void G_AIGroundRecoveryCandidate(const vec3_t wanted, int attempt, int number,
    vec3_t out, float *distance)
{
    /* Rotate the search across failed attempts. A clear forward stride is
     * last, so a bot cannot repeatedly choose the original obstructed edge.
     * After every full fan, try smaller but still useful clearance steps. */
    static const int offsets[] = {90, -90, 45, -45, 135, -135, 180, 0};
    const int side = (number & 1) ? -1 : 1;
    vec3_t angles = {0, vectoyaw(wanted) + side * offsets[attempt & 7], 0};
    AngleVectors(angles, out, NULL, NULL);
    *distance = (attempt & 8) ? 36.0f : 64.0f;
}

static qboolean G_AIGroundRecoveryProof(gentity_t *self, const vec3_t dir, float distance, trace_t *obstruction)
{
    if (!(distance >= 12.0f && distance <= 192.0f)) return qfalse;
    /* BODY is mandatory, including squadmates. World proof also rejects
     * botclip/hazards and holes between the endpoints. */
    return G_FindCrowdStepWithTrace(self, dir, distance, STEPSIZE * 2, obstruction) &&
        G_CheckGroundPath(self, dir, distance, STEPSIZE * 2);
}

static qboolean G_AIGroundRecoveryWalk(gentity_t *self, usercmd_t *cmd,
    const vec3_t direction)
{
    playerState_t *ps = &self->client->ps;
    vec3_t angles = {0, SHORT2ANGLE(cmd->angles[YAW] + ps->delta_angles[YAW]), 0};
    vec3_t fwd, right;
    AngleVectors(angles, fwd, right, NULL);
    usercmd_t step = *cmd;
    step.buttons |= BUTTON_WALKING;
    step.forwardmove = ClampChar((int)roundf(80 * DotProduct(direction, fwd)));
    step.rightmove = ClampChar((int)roundf(80 * DotProduct(direction, right)));
    int baseSpeed = self->NPC ? self->NPC->stats.walkSpeed : ps->basespeed;
    if (baseSpeed <= 0 || (!step.forwardmove && !step.rightmove)) return qfalse;
    const float speed = BG_CalculateClientSpeed(ps, &step, step.serverTime, baseSpeed, qtrue);
    if (!(speed > 0 && speed < 10000)) return qfalse;
    const float dt = fmaxf(0.001f, fminf(1.0f,
        (step.serverTime - ps->commandTime) * 0.001f + 0.033f));
    const float velocity = sqrtf(ps->velocity[0]*ps->velocity[0] + ps->velocity[1]*ps->velocity[1]);
    const float reach = fmaxf(24, 12 + fmaxf(velocity, speed) * (dt + 1.0f/6.0f));
    /* Decode the actual quantized steering direction used by Pmove. */
    vec3_t actual;
    VectorScale(fwd, step.forwardmove, actual);
    VectorMA(actual, step.rightmove, right, actual);
    if (!VectorNormalize(actual) || !G_AIGroundRecoveryProof(self, actual, reach, NULL)) return qfalse;
    *cmd = step;
    VectorCopy(actual, ps->moveDir);
    ps->basespeed = baseSpeed;
    ps->speed = speed;
    return qtrue;
}

qboolean G_AIGroundRecoveryCommand(gentity_t *self, usercmd_t *cmd)
{
    if (!cmd || !G_AIGroundRecoveryTarget(self)) return qfalse;
    crowdAvoid_t *state = G_CrowdState(self);
    if (!G_AIGroundRecoveryAllowed(self) || cmd->upmove > 0 ||
        /* Ordinary passing and a proven priority/merge reservation have a
         * finite independent controller. Don't break a live single file. */
        self->client->passUntil > level.time || self->client->passUsedUntil > level.time ||
        (state->requestPriority > 1 && state->requestStarted &&
         level.time - state->requestStarted < 20000) ||
        (state->mergeOwner && state->requestStarted &&
         level.time - state->requestStarted < 20000 && G_CrowdMergeBusy(state))) {
        G_AIGroundRecoveryReset(state);
        return qfalse;
    }
    const int now = level.time;
    const qboolean rawIntent = state->recoveryIntentAt > 0 && state->recoveryIntentAt <= now &&
        now - state->recoveryIntentAt <= OBP_RECOVERY_INTENT_MS;
    const qboolean commandMove = abs(cmd->forwardmove) >= 8 || abs(cmd->rightmove) >= 8;
    const qboolean stalled = G_AIGroundRecoveryObserve(state, self->client->ps.origin,
        now, rawIntent || commandMove);
    if (!rawIntent && commandMove) {
        vec3_t angles = {0, SHORT2ANGLE(cmd->angles[YAW] + self->client->ps.delta_angles[YAW]), 0};
        vec3_t fwd, right;
        AngleVectors(angles, fwd, right, NULL);
        VectorScale(fwd, cmd->forwardmove, state->recoveryIntent);
        VectorMA(state->recoveryIntent, cmd->rightmove, right, state->recoveryIntent);
        VectorNormalize(state->recoveryIntent);
    }
    if (state->recoveryUntil) {
        vec3_t delta;
        VectorSubtract(self->client->ps.origin, state->recoveryStart, delta);
        const float advanced = DotProduct(delta, state->recoveryDir);
        if (advanced >= state->recoveryDistance - 8.0f) {
            state->recoveryUntil = 0;
            state->recoverySince = now;
            VectorCopy(self->client->ps.origin, state->recoveryAnchor);
            state->recoveryNextTry = now + OBP_RECOVERY_RETRY_MS;
            return qfalse;
        }
        if (state->recoveryUntil <= now) {
            state->recoveryUntil = 0;
            state->recoveryNextTry = now + OBP_RECOVERY_RETRY_MS;
        } else {
            G_AIGroundRecoveryBudget();
            if (obpRecoveryCommands >= OBP_RECOVERY_COMMAND_LIMIT) return qfalse;
            ++obpRecoveryCommands;
            if (G_AIGroundRecoveryWalk(self, cmd, state->recoveryDir)) return qtrue;
            state->recoveryUntil = 0;
            state->recoveryNextTry = now + OBP_RECOVERY_RETRY_MS;
            return qfalse;
        }
    }
    if (!stalled || state->recoveryNextTry > now) return qfalse;
    G_AIGroundRecoveryBudget();
    if (obpRecoveryProbes >= OBP_RECOVERY_PROBE_LIMIT ||
        obpRecoveryCommands >= OBP_RECOVERY_COMMAND_LIMIT) {
        state->recoveryNextTry = now + 50 + (self->s.number * 13 & 127);
        return qfalse;
    }
    if (!state->recoveryJamAt || now - state->recoveryJamAt >= 12000 ||
        DistanceSquared(self->client->ps.origin, state->recoveryJam) > 96.0f*96.0f) {
        state->recoveryAttempt = 0;
        VectorCopy(self->client->ps.origin, state->recoveryJam);
        VectorCopy(state->recoveryIntent, state->recoveryFan);
        if (self->NPC) NPC_SquadWaypointPhysicalStall(self, state->recoveryIntent);
    }
    state->recoveryJamAt = now;
    vec3_t dir;
    float distance;
    G_AIGroundRecoveryCandidate(state->recoveryFan, state->recoveryAttempt, self->s.number, dir, &distance);
    state->recoveryAttempt = (state->recoveryAttempt + 1) & 15;
    state->recoveryNextTry = now + 100 + (self->s.number * 13 & 127);
    ++obpRecoveryProbes;
    trace_t obstruction;
    memset(&obstruction, 0, sizeof(obstruction));
    obstruction.entityNum = ENTITYNUM_NONE;
    if (!G_AIGroundRecoveryProof(self, dir, distance, &obstruction)) {
        const int blocker = obstruction.entityNum;
        if (blocker >= 0 && blocker < ENTITYNUM_WORLD && blocker != self->s.number &&
            G_CrowdWalker(&g_entities[blocker]) &&
            G_CombatAllied(self, &g_entities[blocker]))
            G_CrowdRequestYield(&g_entities[blocker], dir, 0, self->client->ps.origin);
        return qfalse;
    }
    ++obpRecoveryCommands;
    if (!G_AIGroundRecoveryWalk(self, cmd, dir)) return qfalse;
    /* Retire only the private physical plan. The native objective and its
     * strategic graph continue to exist and are reconsidered after escape. */
    G_CrowdGroundEnd(self, state, OBP_RECOVERY_FOLLOW_MS);
    state->groundStillSince = state->groundOscStarted = state->groundBodyTime = 0;
    state->nextProbe = 0;
    state->recoveryUntil = now + OBP_RECOVERY_FOLLOW_MS;
    state->recoveryDistance = distance;
    VectorCopy(self->client->ps.origin, state->recoveryStart);
    VectorCopy(dir, state->recoveryDir);
    return qtrue;
}

qboolean G_CrowdAvoidMove(gentity_t *self, const vec3_t desired, const vec3_t goal, vec3_t out)
{
    G_AIGroundRecoveryIntent(self, desired);
    vec3_t local;
    qboolean brake;
    if (!G_CrowdGroundDirection(self, desired, goal, local, &brake))
        return G_CrowdAvoidMoveNative(self, desired, goal, out);
    crowdAvoid_t *state = G_CrowdState(self);
    if (state->groundHolding) {
        VectorCopy(state->groundIntent, state->desired);
        VectorCopy(state->groundObservedGoal, state->goal);
        G_CrowdRemember(self, state, vec3_origin, CROWD_SIDE, out);
        state->groundCommandTime = level.time;
        VectorCopy(self->client->ps.origin, state->groundCommandOrigin);
        VectorClear(state->groundCommand);
        return qtrue;
    }
    if (brake) {
        VectorSubtract(state->groundPath[state->groundIndex], self->client->ps.origin, state->desired);
        state->desired[2] = 0;
        VectorNormalize(state->desired);
        state->groundBraked = qtrue;
        G_CrowdRemember(self, state, vec3_origin, CROWD_SIDE, out);
    } else {
        if (state->groundBraked) {
            // A private speed/stance brake is not a native traffic decision.
            // Do not feed its cached zero back into a newly accepted stride.
            state->groundBraked = qfalse;
            state->kind = CROWD_NONE;
            state->nextProbe = 0;
        }
        int blocker;
        const int step = G_CrowdGroundStep(self, local,
            state->groundPath[state->groundIndex], state->groundMoveCap, &blocker);
        if (step == CROWD_GROUND_STEP_CLEAR) {
            VectorCopy(local, state->desired);
            VectorCopy(state->groundPath[state->groundIndex], state->goal);
            state->blockedSince = 0;
            state->blocker = ENTITYNUM_NONE;
            G_CrowdRemember(self, state, local, CROWD_SIDE, out);
        } else if (step == CROWD_GROUND_STEP_BODY) {
            G_CrowdGroundRenewClearance(self, blocker, local);
            // An actual actor before the point still owns normal collision
            // and yield arbitration. It is not a false beyond-corner hit.
            if (!G_CrowdAvoidMoveNative(self, local, state->groundPath[state->groundIndex], out))
                G_CrowdRemember(self, state, vec3_origin, CROWD_SIDE, out);
            if (VectorLengthSquared(out) > .0001f && DotProduct(out, local) < .98f)
                state->groundRecheck = qtrue;
        } else {
            state->groundRecheck = qtrue;
            state->groundBraked = qtrue;
            state->groundMoveCap = 0;
            G_CrowdRemember(self, state, vec3_origin, CROWD_SIDE, out);
        }
    }
    if (!G_CrowdGroundOwnsMove(self, state)) {
        G_CrowdGroundEnd(self, state, 500);
        return qtrue;
    }
    state->groundCommandTime = level.time;
    VectorCopy(self->client->ps.origin, state->groundCommandOrigin);
    VectorCopy(out, state->groundCommand);
    return qtrue;
}

// This consumer answers a physical request to make room; it does not
// observe a new navigation intention. NPC behavior runs less often than
// ClientThink, and its inherited zero command between behavior updates must
// not erase the real route's accumulated no-progress time or queued search.
// A private command is reusable only at its exact accepted time and origin;
// otherwise ordinary idle clearance is the only permitted movement here.
qboolean G_CrowdIdleYield(gentity_t *self, vec3_t out)
{
    vec3_t command;
    float cap;
    qboolean duck;
    if (!self || !self->NPC || self->s.number < 0 || self->s.number >= ENTITYNUM_WORLD ||
        !G_CrowdWalker(self)) return qfalse;
    crowdAvoid_t *state = G_CrowdState(self);
    // Reject an invalidated private plan before the native decision cache
    // can return its old direction during the same physics frame.
    if (state->groundRepairUntil && (state->groundRepairUntil <= level.time ||
        !G_CrowdGroundOwnsMove(self, state) || !G_CrowdGroundBoundsMatch(self, state) ||
        self->NPC->goalEntity != state->groundNpcGoal))
        G_CrowdGroundEnd(self, state, 500);
    if (state->groundHolding && (!G_CrowdGroundOwnsMove(self, state) ||
        !G_CrowdGroundSearchActive(self, state->groundObservedGoal)))
        G_CrowdGroundStopHolding(state);
    if (state->groundCount && (state->groundUntil <= level.time ||
        !G_CrowdGroundOwnsMove(self, state) || !G_CrowdGroundBoundsMatch(self, state) ||
        self->NPC->goalEntity != state->groundNpcGoal))
        G_CrowdGroundEnd(self, state, 500);
    if (G_CrowdGroundCommand(self, command, &cap, &duck)) {
        VectorCopy(command, out);
        return qtrue;
    }
    return G_CrowdAvoidMoveNative(self, vec3_origin, self->client->ps.origin, out);
}

// Map geometry shared by actors approaching the same narrow passage.
typedef struct {
	vec3_t center, axis;
	float width;
	int trafficUntil[2];
} passage_t;
#define MAX_CROWD_PASSAGES 64
static passage_t passages[MAX_CROWD_PASSAGES];
static int numPassages, nextPassage, passageMapTime;

static float G_PassageRemaining(const gentity_t *self)
{
	vec3_t delta;
	VectorSubtract(self->client->passExit, self->client->ps.origin, delta);
	const float ahead = DotProduct(delta, self->client->passAxis);
	VectorMA(delta, -ahead, self->client->passAxis, delta);
	delta[2] = 0;
	return fmaxf(0.0f, ahead) + VectorLength(delta);
}

static qboolean G_EnterPassage(gentity_t *self, const passage_t *p, const vec3_t heading, const vec3_t goal)
{
	gclient_t *cl = self->client;
	vec3_t destination;
	VectorSubtract(goal, p->center, destination);
	float dot = DotProduct(destination, p->axis);
	if (fabsf(dot) < 64 || fabsf(DotProduct(heading, p->axis)) < 0.25f)
		return qfalse;
	vec3_t axis, right, relative, lane, mins, entry, exit, floor;
	VectorScale(p->axis, dot > 0 ? 1 : -1, axis);
	VectorSet(right, axis[1], -axis[0], 0);
	VectorSubtract(self->r.currentOrigin, p->center, relative);
	float progress = DotProduct(relative, axis);
	if (progress < -198 || progress > 95 || fabsf(relative[2]) > STEPSIZE ||
		fabsf(DotProduct(relative, right)) > 115)
		return qfalse;
	float half = fabsf(right[0]) * fmaxf(-self->r.mins[0],self->r.maxs[0]) +
		fabsf(right[1]) * fmaxf(-self->r.mins[1],self->r.maxs[1]);
	if (p->width < 2 * half + 5)
		return qfalse;
	const qboolean singleFile = p->width < 4 * half + 5;
	VectorMA(p->center, singleFile ? 0 : p->width * 0.5f - half - 2.5f, right, lane);
	VectorMA(lane, -75, axis, entry);
	VectorMA(lane, 115, axis, exit);
	VectorCopy(self->r.mins, mins);
	mins[2] += STEPSIZE;
	trace_t tr;
	int mask = MASK_SOLID | CONTENTS_BOTCLIP;
	trap_Trace(&tr, entry, mins, self->r.maxs, exit, self->s.number, mask);
	if (tr.startsolid || tr.fraction < 1)
		return qfalse;
	vec3_t align;
	VectorMA(lane, progress, axis, align);
	const float *first = progress < -20 ? align : exit;
	trap_Trace(&tr, self->r.currentOrigin, mins, self->r.maxs, first, self->s.number, mask);
	if (tr.startsolid || tr.fraction < 1)
		return qfalse;
	// A doorway can open over a drop. Require floor through the passage.
	for (int i = -75; i <= 115; i += 38) {
		vec3_t ground;
		VectorMA(lane, i, axis, ground);
		VectorCopy(ground, floor);
		floor[2] -= 2 * STEPSIZE + 1;
		trap_Trace(&tr, ground, mins, self->r.maxs, floor, self->s.number, MASK_SOLID);
		if (tr.startsolid || tr.fraction >= 1 || tr.entityNum != ENTITYNUM_WORLD || tr.plane.normal[2] < 0.7f)
			return qfalse;
	}
	VectorCopy(axis, cl->passAxis);
	VectorCopy(entry, cl->passEntry);
	VectorCopy(exit, cl->passExit);
	cl->passUntil = level.time + 3000;
	crowdAvoid_t *state = G_CrowdState(self);
	state->passageWidth = p->width;
	state->passageBestDistance = G_PassageRemaining(self);
	state->passageProgressTime = level.time;
	return qtrue;
}

// Keep ordinary one-way routes on their normal movement path.
static qboolean G_PassageHasOpposingTraffic(gentity_t *self, passage_t *p)
{
	gclient_t *cl = self->client;
	int side = DotProduct(cl->passAxis, p->axis) > 0 ? 0 : 1;
	vec3_t offset;
	VectorSubtract(self->r.currentOrigin, p->center, offset);
	if (DotProduct(offset, cl->passAxis) < 25)
		p->trafficUntil[side] = level.time + 3500;
	if (p->trafficUntil[1 - side] > level.time)
		return qtrue;
	cl->passUntil = 0;
	return qfalse;
}

// A bridge has the same two parallel side faces as a hallway, but they
// are below the feet. First prove there is a real floor and void at both sides,
// then query those faces to recover their exact axis/width. This runs only on
// the existing staggered passage discovery timer, never once per actor frame.
static qboolean G_PassageBridgeEdges(gentity_t *self, const vec3_t sample,
	const vec3_t right, trace_t walls[2])
{
	vec3_t start, below;
	trace_t floor;
	VectorCopy(sample, start);
	start[2] += STEPSIZE;
	VectorCopy(sample, below);
	below[2] += self->r.mins[2] - STEPSIZE * 2;
	trap_Trace(&floor, start, NULL, NULL, below, self->s.number, MASK_SOLID | CONTENTS_BOTCLIP);
	if (floor.startsolid || floor.allsolid || floor.fraction >= 1.0f ||
		floor.entityNum != ENTITYNUM_WORLD || floor.plane.normal[2] < 0.7f ||
		(floor.contents & CONTENTS_BOTCLIP)) return qfalse;
	for (int side = 0; side < 2; ++side) {
		trace_t support;
		VectorMA(sample, side ? -80 : 80, right, start);
		start[2] = floor.endpos[2] + 4;
		VectorCopy(start, below);
		below[2] = floor.endpos[2] - STEPSIZE * 2;
		trap_Trace(&support, start, NULL, NULL, below, self->s.number, MASK_SOLID | CONTENTS_BOTCLIP);
		if (support.startsolid || support.allsolid || support.fraction < 1.0f) return qfalse;
		start[2] = below[2] = floor.endpos[2] - 1;
		below[0] = sample[0]; below[1] = sample[1];
		trap_Trace(&walls[side], start, NULL, NULL, below, self->s.number, MASK_SOLID | CONTENTS_BOTCLIP);
		if (walls[side].startsolid || walls[side].allsolid || walls[side].fraction >= 1.0f ||
			walls[side].entityNum != ENTITYNUM_WORLD || fabsf(walls[side].plane.normal[2]) > 0.05f ||
			(walls[side].contents & CONTENTS_BOTCLIP)) return qfalse;
		// Passage centers are expressed at actor-origin height, not at the
		// below-floor query height used solely to discover the side plane.
		walls[side].endpos[2] = sample[2];
		// Hallway observations point inward across their clear space; deck
		// side planes point outward from the solid. Normalize that convention
		// for the shared passage width/axis calculation only.
		VectorScale(walls[side].plane.normal, -1, walls[side].plane.normal);
	}
	return DotProduct(walls[0].plane.normal, walls[1].plane.normal) < -0.98f;
}

static qboolean G_PassageStep(gentity_t *self, const vec3_t direction, float distance, float drop)
{
	return G_FindCrowdStep(self, direction, distance, drop) &&
		G_CheckGroundPath(self, direction, distance, drop);
}

// Find parallel, opposing wall faces ahead of a grounded waypoint follower.
qboolean G_PassageDirection(gentity_t *self, const vec3_t travel, const vec3_t goal, vec3_t direction)
{
	if (!self || !self->client || self->s.number < 0 || self->s.number >= MAX_GENTITIES)
		return qfalse;
	gclient_t *cl = self->client;
	if (cl->ps.groundEntityNum != ENTITYNUM_WORLD || self->m_pVehicle || cl->ps.m_iVehicleNum ||
		cl->ps.pm_type != PM_NORMAL || (cl->ps.pm_flags & PMF_STUCK_TO_WALL))
		return qfalse;
	vec3_t delta;
	if (cl->passUntil > level.time) {
		VectorSubtract(cl->passExit, self->r.currentOrigin, delta);
		vec3_t toGoal;
		VectorSubtract(goal, cl->passExit, toGoal);
		float remaining = DotProduct(delta, cl->passAxis);
		if (remaining < 6 || remaining > 318 || DotProduct(toGoal, cl->passAxis) < -55 ||
			fabsf(delta[2]) > STEPSIZE)
			cl->passUntil = 0;
	}
	if (cl->passUntil <= level.time) {
		if (cl->passCheck > level.time)
			return qfalse;
		cl->passCheck = level.time + 350 + (self->s.number % 11) * 13;
		vec3_t forward = {travel[0], travel[1], 0}, right;
		if (!VectorNormalize(forward))
			return qfalse;
		if (passageMapTime != level.startTime) {
			numPassages = nextPassage = 0;
			passageMapTime = level.startTime;
		}
		for (int i = 0; i < numPassages; ++i)
			if (G_EnterPassage(self, &passages[i], forward, goal)) {
				if (!G_PassageHasOpposingTraffic(self, &passages[i]))
					return qfalse;
				break;
			}
		VectorSet(right, forward[1], -forward[0], 0);
		for (int ahead = 0; cl->passUntil <= level.time && ahead <= 144; ahead += 36) {
			vec3_t sample, end;
			trace_t walls[2];
			VectorMA(self->r.currentOrigin, ahead, forward, sample);
			VectorMA(sample, 80, right, end);
			trap_Trace(&walls[0], sample, NULL, NULL, end, self->s.number, MASK_SOLID);
			if (walls[0].entityNum != ENTITYNUM_WORLD || walls[0].startsolid || fabsf(walls[0].plane.normal[2]) > 0.05f) {
				if (!G_PassageBridgeEdges(self, sample, right, walls)) continue;
			} else {
				VectorMA(sample, -80, right, end);
				trap_Trace(&walls[1], sample, NULL, NULL, end, self->s.number, MASK_SOLID);
				if (walls[1].entityNum != ENTITYNUM_WORLD || walls[1].startsolid ||
					DotProduct(walls[0].plane.normal, walls[1].plane.normal) > -0.98f)
					continue;
			}
			const float *normal = walls[0].plane.normal;
			passage_t p = {0};
			VectorSet(p.axis, normal[1], -normal[0], 0);
			VectorSubtract(walls[1].endpos, walls[0].endpos, delta);
			p.width = DotProduct(delta, normal);
			if (p.width < 32 || p.width > 160)
				continue;
			VectorMA(walls[0].endpos, p.width * 0.5f, normal, p.center);
			if (G_EnterPassage(self, &p, forward, goal)) {
				// Short runs of wall produce the same observation from several actors.
				int i;
				for (i = 0; i < numPassages; ++i)
					if (DistanceSquared(passages[i].center,p.center) < 48*48 &&
						fabsf(DotProduct(passages[i].axis,p.axis)) > 0.98f)
						break;
				if (i == numPassages) {
					i = nextPassage;
					passages[i] = p;
					nextPassage = (nextPassage + 1) % MAX_CROWD_PASSAGES;
					if (numPassages < MAX_CROWD_PASSAGES)
						++numPassages;
				}
				if (!G_PassageHasOpposingTraffic(self, &passages[i]))
					return qfalse;
			}
		}
		if (cl->passUntil <= level.time)
			return qfalse;
	}
	crowdAvoid_t *state = G_CrowdState(self);
	const float remaining = G_PassageRemaining(self);
	// A blocked merge/exit can return zero every frame and then acquire the
	// same passage again when its lease expires. Release this local steering
	// if it has made no real progress, so ordinary crowd clearance and route
	// recovery can run. Side-to-side oscillation is not progress toward exit.
	// A proven single-file column keeps its separate, finite right of way.
	const qboolean reservedYield = state->requestPriority > 1 &&
		state->requestStarted && level.time - state->requestStarted < 20000;
	if (reservedYield || remaining <= state->passageBestDistance - 8.0f) {
		state->passageProgressTime = level.time;
		state->passageBestDistance = remaining;
	} else if (level.time - state->passageProgressTime >= 1500) {
		cl->passUntil = cl->passUsedUntil = 0;
		cl->passCheck = level.time + 3000;
		return qfalse;
	}
	cl->passUsedUntil = level.time + 1600;
	VectorSubtract(cl->passExit, self->r.currentOrigin, delta);
	float lead = DotProduct(delta, cl->passAxis);
	vec3_t side;
	VectorMA(delta, -lead, cl->passAxis, side);
	side[2] = 0;
	float lateral = VectorNormalize(side);
	const float half = fabsf(cl->passAxis[1]) * fmaxf(-self->r.mins[0], self->r.maxs[0]) +
		fabsf(cl->passAxis[0]) * fmaxf(-self->r.mins[1], self->r.maxs[1]);
	if (lead < 88 && crowdAvoid[self->s.number].passageWidth < 4 * half + 5) {
		if (!G_CrowdAvoidMove(self, cl->passAxis, goal, direction))
			VectorCopy(cl->passAxis, direction);
		return qtrue;
	}
	if (lead < 88) {
		// Once through the throat, take an open step to the outside of
		// the incoming file. Continue straight where the corridor stays narrow.
		if (cl->passYieldUntil <= level.time) {
			vec3_t right = {cl->passAxis[1], -cl->passAxis[0], 0};
			vec3_t exitDir;
			VectorAdd(cl->passAxis, right, exitDir);
			VectorNormalize(exitDir);
			if (DotProduct(delta, right) > -40 && G_PassageStep(self, exitDir, 38, STEPSIZE * 2))
				VectorCopy(exitDir, cl->passYieldDir);
			else if (G_PassageStep(self, cl->passAxis, 30, STEPSIZE * 2))
				VectorCopy(cl->passAxis, cl->passYieldDir);
			else if (G_PassageStep(self, right, 30, STEPSIZE * 2))
				VectorCopy(right, cl->passYieldDir);
			else
				VectorClear(cl->passYieldDir);
			cl->passYieldUntil = level.time + 140 + self->s.number % 67;
		}
		VectorCopy(cl->passYieldDir, direction);
		return qtrue;
	}
	if (lead > 143 && lateral > 7) {
		// Join the file from the approach. If the space beside us is
		// occupied, back out to merge behind it and free the opposite lane.
		if (cl->passYieldUntil > level.time) {
			VectorCopy(cl->passYieldDir, direction);
		} else {
			qboolean rightOfWay = G_PassageStep(self, side, fminf(30, lateral), STEPSIZE * 2);
			if (rightOfWay) {
				VectorCopy(side, direction);
			} else if (lead > 284) {
				// At the edge of the approach, let the normal route mover
				// choose a gap. Two distant queues must not wait on each other.
				cl->passUntil = 0;
				cl->passCheck = level.time + 500;
				return qfalse;
			} else {
				VectorScale(cl->passAxis, -1, direction);
				if (!G_PassageStep(self, direction, 38, STEPSIZE * 2)) {
					VectorMA(direction, 1.0f, side, direction);
					VectorNormalize(direction);
					if (!G_PassageStep(self, direction, 38, STEPSIZE * 2)) {
						// Boxed in on three sides. Clear the oncoming file
						// by yielding into the open approach before merging.
						VectorScale(side, -1, direction);
						if (!G_PassageStep(self, direction, 36, STEPSIZE * 2))
							VectorClear(direction);
					}
				}
				VectorCopy(direction, cl->passYieldDir);
				cl->passYieldUntil = level.time + 220 + self->s.number % 90;
			}
		}
	} else {
		VectorMA(delta, -fmaxf(0, lead - 16), cl->passAxis, direction);
	}
	direction[2] = 0;
	VectorNormalize(direction);
	return qtrue;
}

// Called from server pmove for an AI infantry actor supported by another actor.
void G_StepOffActor(gentity_t *self, usercmd_t *cmd)
{
	gclient_t *cl = self->client;
	// Bot commands have already passed the final swept landing check; NPCs
	// retain their native jump controller. A ground dismount must not erase
	// a valid Force takeoff or redirect an attached hook/active flight.
	// Keep ordinary actor-top dismounts checked.
	if ((cl->ps.pm_flags & (PMF_GRAPPLE_PULL | PMF_STUCK_TO_WALL)) ||
		cl->jetPackOn || cl->ps.pm_type == PM_JETPACK ||
		(cl->ps.eFlags & (EF_JETPACK_ACTIVE | EF_JETPACK_FLAMING)))
		return;
	if (cmd->upmove > 0 && !(cl->ps.pm_flags & PMF_JUMP_HELD) &&
		(cl->ps.fd.forcePowersKnown & (1 << FP_LEVITATION)) &&
		cl->ps.fd.forcePowerLevel[FP_LEVITATION] > FORCE_LEVEL_0 &&
		cl->ps.fd.forcePowerLevel[FP_LEVITATION] < NUM_FORCE_POWER_LEVELS &&
		cl->ps.fd.forcePower >= FATIGUE_JUMP && cl->ps.gravity > 0 &&
		cl->ps.fd.forceGripBeingGripped < level.time &&
		self->waterlevel <= 1 && !cl->noclip && !self->m_pVehicle &&
		!cl->ps.m_iVehicleNum && !BG_InSpecialJump(cl->ps.legsAnim) &&
		!BG_SaberInSpecial(cl->ps.saberMove) &&
		!BG_SaberInSpecialAttack(cl->ps.legsAnim) &&
		BG_CanUseFPNow(g_gametype.integer, &cl->ps, cmd->serverTime, FP_LEVITATION))
		return;
	int support = cl->ps.groundEntityNum;
	int now = cl->ps.commandTime;
	if (support != cl->crowdSupport || cl->crowdRetryTime <= now || cl->crowdRetryTime > now + 400) {
		vec3_t outward;
		VectorSubtract(cl->ps.origin, g_entities[support].r.currentOrigin, outward);
		outward[2] = 0;
		float yaw = VectorLengthSquared(outward) > 4 ? vectoyaw(outward) : (self->s.number % 8) * 45.0f;
		static const int offsets[] = {0, 45, -45, 90, -90, 135, -135, 180};
		// A ring of bodies may cover the short landing points. Vary failed
		// probes between retries and try the next clear patch of floor.
		if (cl->crowdSupport == support && VectorCompare(cl->crowdExitDir, vec3_origin))
			yaw += ((now / 220) & 1) * 22.5f;
		cl->crowdSupport = support;
		cl->crowdRetryTime = now + 200 + (self->s.number & 63);
		VectorClear(cl->crowdExitDir);
		for (int reach = 56; reach <= 88 && VectorCompare(cl->crowdExitDir, vec3_origin); reach += 32) {
			for (int i = 0; i < 8; ++i) {
				vec3_t angles = {0, 0, 0}, dir;
				angles[YAW] = yaw + offsets[i];
				AngleVectors(angles, dir, NULL, NULL);
				if (G_FindCrowdStep(self, dir, reach, 160)) {
					VectorCopy(dir, cl->crowdExitDir);
					break;
				}
			}
		}
		if (VectorCompare(cl->crowdExitDir, vec3_origin)) {
			// A dense ring can leave no floor landing within the dismount
			// probe. Ask the supporting AI to make checked room rather than
			// leaving both actors permanently parked on top of one another.
			vec3_t angles = {0, 0, 0}, forward, right, flow;
			angles[YAW] = cl->ps.viewangles[YAW];
			AngleVectors(angles, forward, right, NULL);
			VectorScale(forward, cmd->forwardmove, flow);
			VectorMA(flow, cmd->rightmove, right, flow);
			flow[2] = 0;
			if (!VectorNormalize(flow)) {
				angles[YAW] = yaw;
				AngleVectors(angles, flow, NULL, NULL);
			}
			G_CrowdRequestYield(&g_entities[support], flow, 0, self->client->ps.origin);
		}
	}
	vec3_t angles = {0, 0, 0}, forward, right;
	angles[YAW] = cl->ps.viewangles[YAW];
	AngleVectors(angles, forward, right, NULL);
	cmd->forwardmove = ClampChar((int)roundf(127 * DotProduct(forward, cl->crowdExitDir)));
	cmd->rightmove = ClampChar((int)roundf(127 * DotProduct(right, cl->crowdExitDir)));
	if (cmd->upmove > 0)
		cmd->upmove = 0;
	if (self->NPC) {
		VectorCopy(cl->crowdExitDir, cl->ps.moveDir);
		// Idle infantry can have a base speed of zero. Use their ordinary
		// walk speed for this dismount command only.
		if (!VectorCompare(cl->crowdExitDir, vec3_origin) && cl->ps.speed < self->NPC->stats.walkSpeed)
			cl->ps.speed = self->NPC->stats.walkSpeed;
	}
}

/*
-------------------------
NAVNEW_DanceWithBlocker
-------------------------
*/
qboolean NAVNEW_DanceWithBlocker( gentity_t *self, gentity_t *blocker, vec3_t movedir, vec3_t right )
{//sees if blocker has any lateral movement
	if ( blocker->client && !VectorCompare( blocker->client->ps.velocity, vec3_origin ) )
	{
		vec3_t blocker_movedir;
		float dot;

		VectorCopy( blocker->client->ps.velocity, blocker_movedir );
		blocker_movedir[2] = 0;//cancel any vertical motion
		dot = DotProduct( blocker_movedir, right );
		if ( dot > 50.0f )
		{//he's moving to the right of me at a relatively good speed
			//go to my left
			VectorMA( movedir, -1, right, movedir );
			VectorNormalize( movedir );
			return qtrue;
		}
		else if ( dot < -50.0f )
		{//he's moving to the left of me at a relatively good speed
			//go to my right
			VectorAdd( right, movedir, movedir );
			VectorNormalize( movedir );
			return qtrue;
		}
		/*
		vec3_t	block_pos;
		trace_t	tr;
		VectorScale( blocker_movedir, -1, blocker_movedir );
		VectorMA( self->r.currentOrigin, blocked_dist, blocker_movedir, block_pos );
		if ( NAVNEW_CheckAhead( self, block_pos, tr, ( self->clipmask & ~CONTENTS_BODY )|CONTENTS_BOTCLIP ) )
		{
			VectorCopy( blocker_movedir, movedir );
			return qtrue;
		}
		*/
	}
	return qfalse;
}

/*
-------------------------
NAVNEW_SidestepBlocker
-------------------------
*/
qboolean NAVNEW_SidestepBlocker( gentity_t *self, gentity_t *blocker, vec3_t blocked_dir, float blocked_dist, vec3_t movedir, vec3_t right )
{//trace to sides of blocker and see if either is clear
	trace_t	tr;
	vec3_t	avoidAngles;
	vec3_t	avoidRight_dir, avoidLeft_dir, block_pos, mins;
	float	rightSucc, leftSucc, yaw, avoidRadius, arcAngle;

	VectorCopy( self->r.mins, mins );
	mins[2] += STEPSIZE;

	//Get the blocked direction
	yaw = vectoyaw( blocked_dir );

	//Get the avoid radius
	avoidRadius = sqrt( ( blocker->r.maxs[0] * blocker->r.maxs[0] ) + ( blocker->r.maxs[1] * blocker->r.maxs[1] ) ) + 
						sqrt( ( self->r.maxs[0] * self->r.maxs[0] ) + ( self->r.maxs[1] * self->r.maxs[1] ) );

	//See if we're inside our avoidance radius
	arcAngle = ( blocked_dist <= avoidRadius ) ? 135 : ( ( avoidRadius / blocked_dist ) * 90 );

	/*
	float dot = DotProduct( blocked_dir, right );

	//Go right on the first try if that works better
	if ( dot < 0.0f )
		arcAngle *= -1;
	*/

	VectorClear( avoidAngles );

	//need to stop it from ping-ponging, so we have a bit of a debounce time on which side you try
	if ( self->NPC->sideStepHoldTime > level.time )
	{
		if ( NAVNEW_OBPReuseSideStep( self, blocker, movedir ) )
		{
			return qtrue;
		}
		if ( self->NPC->lastSideStepSide == -1 )//left
		{
			arcAngle *= -1;
		}//else right
		avoidAngles[YAW] = AngleNormalize360( yaw + arcAngle );
		AngleVectors( avoidAngles, movedir, NULL, NULL );
		VectorMA( self->r.currentOrigin, blocked_dist, movedir, block_pos );
		obp_aiNpcAvoidSideTraceChecks++;
		trap_Trace( &tr, self->r.currentOrigin, mins, self->r.maxs, block_pos, self->s.number, self->clipmask|CONTENTS_BOTCLIP );
		if ( tr.fraction == 1.0 && !tr.allsolid && !tr.startsolid )
		{
			NAVNEW_OBPStoreSideStep( self, blocker, movedir );
			return qtrue;
		}
		NAVNEW_OBPInvalidateSideStep( self );
		self->NPC->sideStepHoldTime = 0;
		arcAngle = fabsf(arcAngle);
	}

	//test right
	avoidAngles[YAW] = AngleNormalize360( yaw + arcAngle );
	AngleVectors( avoidAngles, avoidRight_dir, NULL, NULL );

	VectorMA( self->r.currentOrigin, blocked_dist, avoidRight_dir, block_pos );
		
	obp_aiNpcAvoidSideTraceChecks++;
	trap_Trace( &tr, self->r.currentOrigin, mins, self->r.maxs, block_pos, self->s.number, self->clipmask|CONTENTS_BOTCLIP );

	if ( !tr.allsolid && !tr.startsolid )
	{
		if ( tr.fraction >= 1.0f )
		{//all clear, go for it (favor the right if both are equal)
			VectorCopy( avoidRight_dir, movedir );
			self->NPC->lastSideStepSide = 1;
			self->NPC->sideStepHoldTime = level.time + 2000;
			NAVNEW_OBPStoreSideStep( self, blocker, movedir );
			return qtrue;
		}
		rightSucc = tr.fraction;
	}
	else
	{
		rightSucc = 0.0f;
	}

	//now test left
	arcAngle *= -1;

	avoidAngles[YAW] = AngleNormalize360( yaw + arcAngle );
	AngleVectors( avoidAngles, avoidLeft_dir, NULL, NULL );

	VectorMA( self->r.currentOrigin, blocked_dist, avoidLeft_dir, block_pos );
		
	obp_aiNpcAvoidSideTraceChecks++;
	trap_Trace( &tr, self->r.currentOrigin, mins, self->r.maxs, block_pos, self->s.number, self->clipmask|CONTENTS_BOTCLIP );

	if ( !tr.allsolid && !tr.startsolid )
	{
		if ( tr.fraction >= 1.0f )
		{//all clear, go for it (right side would have already succeeded if as good as this)
			VectorCopy( avoidLeft_dir, movedir );
			self->NPC->lastSideStepSide = -1;
			self->NPC->sideStepHoldTime = level.time + 2000;
			NAVNEW_OBPStoreSideStep( self, blocker, movedir );
			return qtrue;
		}
		leftSucc = tr.fraction;
	}
	else
	{
		leftSucc = 0.0f;
	}

	if ( leftSucc == 0.0f && rightSucc == 0.0f )
	{//both sides failed
		return qfalse;
	}

	if ( rightSucc*blocked_dist >= avoidRadius || leftSucc*blocked_dist >= avoidRadius ) 
	{//the traces hit something, but got a relatively good distance
		if ( rightSucc >= leftSucc )
		{//favor the right, all things being equal
			VectorCopy( avoidRight_dir, movedir );
			self->NPC->lastSideStepSide = 1;
			self->NPC->sideStepHoldTime = level.time + 2000;
		}
		else
		{
			VectorCopy( avoidLeft_dir, movedir );
			self->NPC->lastSideStepSide = -1;
			self->NPC->sideStepHoldTime = level.time + 2000;
		}
		NAVNEW_OBPStoreSideStep( self, blocker, movedir );
		return qtrue;
	}

	//if neither are enough, we probably can't get around him
	return qfalse;
}

// Native NPC sidesteps can succeed before the shared crowd solver runs. Prove
// support for these ordinary ground moves too; the raised-feet body trace in
// NAVNEW_SidestepBlocker (including its cached result) cannot see a bridge edge.
// Account for the speed NPC_MoveToGoal assigns after selecting its direction.
static qboolean NAVNEW_GroundBypassSafe(gentity_t *self, const vec3_t direction)
{
	if (!G_CrowdWalker(self))
		return qtrue;
	const playerState_t *ps = &self->client->ps;
	usercmd_t command = {0};
	command.forwardmove = 127;
	command.weapon = ps->weapon;
	int baseSpeed = ps->basespeed;
	if (self->NPC && self->NPC->stats.runSpeed > baseSpeed)
		baseSpeed = self->NPC->stats.runSpeed;
	const float speed = fmaxf(fmaxf(ps->speed,
		BG_CalculateClientSpeed(ps, &command, level.time, baseSpeed, qtrue)),
		sqrtf(ps->velocity[0] * ps->velocity[0] + ps->velocity[1] * ps->velocity[1]));
	const float dt = fminf(0.2f, fmaxf(0.001f, (level.time - ps->commandTime) * 0.001f));
	const float reach = fmaxf(32.0f, speed * (dt + 1.0f / 6.0f) + 12.0f);
	return reach <= 192.0f && G_CheckGroundPath(self, direction, reach, STEPSIZE * 2);
}

/*
-------------------------
NAVNEW_Bypass
-------------------------
*/
qboolean NAVNEW_Bypass( gentity_t *self, gentity_t *blocker, vec3_t blocked_dir, float blocked_dist, vec3_t movedir, qboolean setBlockedInfo ) 
{
	vec3_t	moveangles, right;

	//Draw debug info if requested
	if ( NAVDEBUG_showCollision )
	{
		G_DrawEdge( self->r.currentOrigin, blocker->r.currentOrigin, EDGE_NORMAL );
	}

	vectoangles( movedir, moveangles );
	moveangles[2] = 0;
	AngleVectors( moveangles, NULL, right, NULL );

	//Check to see what dir the other guy is moving in (if any) and pick the opposite dir
	vec3_t crossingDir, desiredDir;
	VectorCopy(movedir, desiredDir);
	VectorCopy(movedir, crossingDir);
	if ( NAVNEW_DanceWithBlocker( self, blocker, crossingDir, right ) &&
		(FlyingCreature(self) || G_FindCrowdStep(self, crossingDir, 32, STEPSIZE * 2)) &&
		NAVNEW_GroundBypassSafe(self, crossingDir) )
	{
		VectorCopy(crossingDir, movedir);
		return qtrue;
	}

	//Okay, so he's not moving to my side, see which side of him is most clear
	if ( NAVNEW_SidestepBlocker( self, blocker, blocked_dir, blocked_dist, movedir, right ) )
	{
		int ground = self->client->ps.groundEntityNum;
		if (ground >= 0 && ground < ENTITYNUM_WORLD && g_entities[ground].s.eType == ET_MOVER &&
			!G_FindCrowdStep(self, movedir, 32, STEPSIZE * 2)) {
			NAVNEW_OBPInvalidateSideStep(self);
			VectorCopy(desiredDir, movedir);
			return qfalse;
		}
		if (NAVNEW_GroundBypassSafe(self, movedir))
			return qtrue;
		NAVNEW_OBPInvalidateSideStep(self);
		self->NPC->sideStepHoldTime = 0;
	}

	// A rejected side must not leak into CheckDoubleBlock's forward retry.
	VectorCopy(desiredDir, movedir);
	//Neither side is clear, tell him to step aside
	NAVNEW_PushBlocker( self, blocker, right, setBlockedInfo );

	return qfalse;
}

/*
-------------------------
NAVNEW_CheckDoubleBlock
-------------------------
*/
qboolean NAVNEW_CheckDoubleBlock( gentity_t *self, gentity_t *blocker, vec3_t blocked_dir )
{
	//Stop double waiting
	if ( ( blocker->NPC ) && ( blocker->NPC->blockingEntNum == self->s.number ) )
		return qtrue;

	return qfalse;
}

/*
-------------------------
NAVNEW_ResolveEntityCollision
-------------------------
*/
extern void CalcTeamDoorCenter ( gentity_t *ent, vec3_t center );
qboolean NAVNEW_ResolveEntityCollision( gentity_t *self, gentity_t *blocker, vec3_t movedir, vec3_t pathDir, qboolean setBlockedInfo )
{
	vec3_t	blocked_dir;
	float blocked_dist;

	//Doors are ignored
	if ( Q_stricmp( blocker->classname, "func_door" ) == 0 )
	{
		vec3_t center;
		CalcTeamDoorCenter ( blocker, center );
		if ( DistanceSquared( self->r.currentOrigin, center ) > MIN_DOOR_BLOCK_DIST_SQR )
			return qtrue;
	}

	VectorSubtract( blocker->r.currentOrigin, self->r.currentOrigin, blocked_dir );
	blocked_dist = VectorNormalize( blocked_dir );

	//Make sure an actual collision is going to happen
//	if ( NAVNEW_PredictCollision( self, blocker, movedir, blocked_dir ) == qfalse )
//		return qtrue;
	
	//First, attempt to walk around the blocker or shove him out of the way
	if ( NAVNEW_Bypass( self, blocker, blocked_dir, blocked_dist, movedir, setBlockedInfo ) )
		return qtrue;

	//Can't get around him... see if I'm blocking him too... if so, I need to just keep moving?
	if ( NAVNEW_CheckDoubleBlock( self, blocker, blocked_dir ) )
		return qtrue;

	if ( setBlockedInfo )
	{
		//Complain about it if we can
		NPC_SetBlocked( self, blocker );
	}

	return qfalse;
}

/*
-------------------------
NAVNEW_AvoidCollision
-------------------------
*/
qboolean NAVNEW_AvoidCollision( gentity_t *self, gentity_t *goal, navInfo_t *info, qboolean setBlockedInfo, int blockedMovesLimit )
{
	vec3_t	movedir;
	vec3_t	movepos;

	// A proved private ground path is applied after ordinary AI goal choice.
	// Merely observing a moving NPC is cheap; search requires a real stall.
	if (goal && G_CrowdWalker(self)) {
		vec3_t recovery;
		qboolean brake;
		if (G_CrowdGroundDirection(self, info->direction, goal->r.currentOrigin, recovery, &brake) &&
			G_CrowdAvoidMove(self, info->direction, goal->r.currentOrigin, movedir)) {
			VectorCopy(movedir, info->direction);
			return qtrue;
		}
	}

	// Keep successful native NPC avoidance. Only an accepted crowd request
	// preempts it; ordinary detours are a fallback after native avoidance fails.
	if (goal && self->s.number >= 0 && self->s.number < MAX_GENTITIES &&
		(crowdAvoid[self->s.number].requestUntil > level.time ||
		crowdAvoid[self->s.number].requestPriority > 0) &&
		G_CrowdAvoidMove(self, info->direction, goal->r.currentOrigin, movedir)) {
		VectorCopy(movedir, info->direction);
		return qtrue;
	}

	if (goal && !FlyingCreature(self) && self->NPC->jumpState == JS_WAITING && goal != self->enemy &&
		info->distance > self->r.maxs[0] && G_PassageDirection(self, info->direction, goal->r.currentOrigin, movedir)) {
		VectorCopy(movedir, info->direction);
		return qtrue;
	}

	// Bodies are moving obstacles. Probe one short stride ahead on foot so
	// followers can close a gap before they start avoiding the leader.
	float lookAhead = FlyingCreature(self) ? MAX_COLL_AVOID_DIST :
		Com_Clamp(36.0f, MAX_COLL_AVOID_DIST, self->r.maxs[0] * 2 + self->client->ps.speed * 0.12f);
	VectorMA(self->r.currentOrigin, fminf(info->distance, lookAhead), info->direction, movepos);
	VectorCopy( info->direction, movedir );

	//Now test against entities. OBP R83 keeps the forward collision trace live.
	obp_aiNpcAvoidFrontChecks++;
	if ( NAV_CheckAhead( self, movepos, &info->trace, CONTENTS_BODY ) == qfalse )
	{
		//Get the blocker
		info->blocker = &g_entities[ info->trace.entityNum ];
		info->flags |= NIF_COLLISION;

		//Ok to hit our goal entity
		if ( goal == info->blocker )
			return qtrue;

		if ( setBlockedInfo )
		{
			if (self->NPC->consecutiveBlockedMoves > blockedMovesLimit && !info->blocker->client) {
				NPC_SetBlocked(self, info->blocker);
				return qfalse;
			}
			if (self->NPC->consecutiveBlockedMoves <= blockedMovesLimit)
				self->NPC->consecutiveBlockedMoves++;
		}
		//See if we're moving along with them
		//if ( NAVNEW_TrueCollision( self, info->blocker, movedir, info->direction ) == qfalse )
		//	return qtrue;

		//Test for blocking by standing on goal
		if ( NAV_TestForBlocked( self, goal, info->blocker, info->distance, &info->flags ) == qtrue )
			return qfalse;

		//If the above function said we're blocked, don't do the extra checks
		/*
		if ( info->flags & NIF_BLOCKED )
			return qtrue;
		*/

		//See if we can get that entity to move out of our way
		if ( NAVNEW_ResolveEntityCollision( self, info->blocker, movedir, info->pathDirection, setBlockedInfo ) == qfalse ) {
			if (goal && G_CrowdAvoidMove(self, info->direction, goal->r.currentOrigin, movedir)) {
				VectorCopy(movedir, info->direction);
				return qtrue;
			}
			return qfalse;
		}

		VectorCopy( movedir, info->direction );
		
		return qtrue;
	}
	else
	{
		if ( setBlockedInfo )
		{
			self->NPC->consecutiveBlockedMoves = 0;
		}
	}

	// Native entity avoidance found no body here, but its BODY-only trace
	// cannot see a pillar or the front face beside a doorway. Add a local
	// world detour only for that missing case; successful native sidesteps
	// above continue to own their motion.
	if (goal && self->s.number >= 0 && self->s.number < MAX_GENTITIES && G_CrowdWalker(self)) {
		trace_t world;
		G_TraceWalkableSlope(self, self->client->ps.origin, movepos,
			(self->clipmask | CONTENTS_BOTCLIP) & ~CONTENTS_BODY, &world);
		if ((world.startsolid || world.allsolid || world.fraction < 1.0f ||
			crowdAvoid[self->s.number].kind == CROWD_WALL) &&
			G_CrowdAvoidMove(self, info->direction, goal->r.currentOrigin, movedir)) {
			VectorCopy(movedir, info->direction);
			return qtrue;
		}
	}

	//Our path is clear, just move there
	if ( NAVDEBUG_showCollision )
	{
		G_DrawEdge( self->r.currentOrigin, movepos, EDGE_MOVEDIR );
	}

	return qtrue;
}

qboolean NAVNEW_TestNodeConnectionBlocked( int wp1, int wp2, gentity_t *ignoreEnt, int goalEntNum, qboolean checkWorld, qboolean checkEnts )
{//see if the direct path between 2 nodes is blocked by architecture or an ent
	vec3_t	pos1, pos2, mins, maxs;
	trace_t	trace;
	int		clipmask = MASK_NPCSOLID|CONTENTS_BOTCLIP;
	int ignoreEntNum;
	vec3_t playerMins, playerMaxs;

	if ( !checkWorld && !checkEnts )
	{//duh, nothing to trace against
		return qfalse;
	}
	VectorSet(playerMins, -15, -15, DEFAULT_MINS_2);
	VectorSet(playerMaxs, 15, 15, DEFAULT_MAXS_2);

	trap_Nav_GetNodePosition( wp1, pos1 );
	trap_Nav_GetNodePosition( wp2, pos2 );

	if ( !checkWorld )
	{
		clipmask &= ~(CONTENTS_SOLID|CONTENTS_MONSTERCLIP|CONTENTS_BOTCLIP);
	}
	if ( !checkEnts )
	{
		clipmask &= ~CONTENTS_BODY;
	}
	if ( ignoreEnt )
	{
		VectorCopy( ignoreEnt->r.mins, mins );
		VectorCopy( ignoreEnt->r.maxs, maxs );
		ignoreEntNum = ignoreEnt->s.number;
	}
	else
	{
		VectorCopy( playerMins, mins );
		VectorCopy( playerMaxs, maxs );
		ignoreEntNum = ENTITYNUM_NONE;
	}
	mins[2] += STEPSIZE;
	//don't let box get inverted
	if ( mins[2] > maxs[2] )
	{	
		mins[2] = maxs[2];
	}

	trap_Trace( &trace, pos1, mins, maxs, pos2, ignoreEntNum, clipmask );
	if ( !trace.allsolid && !trace.startsolid && (trace.fraction >= 1.0f || (goalEntNum != ENTITYNUM_NONE && trace.entityNum == goalEntNum)) )
	{//clear or hit goal
		return qfalse;
	}
	//hit something we weren't supposed to
	return qtrue;
}
/*
-------------------------
NAVNEW_MoveToGoal
-------------------------
*/
int	NAVNEW_MoveToGoal( gentity_t *self, navInfo_t *info )
{
	int			bestNode = WAYPOINT_NONE;
	qboolean	foundClearPath = qfalse;
	vec3_t		origin;
	navInfo_t	tempInfo;
	qboolean	setBlockedInfo = qtrue;
	qboolean	inBestWP, inGoalWP, goalWPFailed = qfalse;
	int			numTries = 0;

	memcpy( &tempInfo, info, sizeof( tempInfo ) );

	//Must have a goal entity to move there
	if( self->NPC->goalEntity == NULL )
		return WAYPOINT_NONE;

	if ( self->waypoint == WAYPOINT_NONE && self->noWaypointTime > level.time )
	{//didn't have a valid one in about the past second, don't look again just yet
		return WAYPOINT_NONE;
	}
	if ( self->NPC->goalEntity->waypoint == WAYPOINT_NONE && self->NPC->goalEntity->noWaypointTime > level.time )
	{//didn't have a valid one in about the past second, don't look again just yet
		return WAYPOINT_NONE;
	}
	if ( self->noWaypointTime > level.time &&
		self->NPC->goalEntity->noWaypointTime > level.time )
	{//just use current waypoints
		bestNode = trap_Nav_GetBestNodeAltRoute2( self->waypoint, self->NPC->goalEntity->waypoint, bestNode );
	}
	else
	{
		// OBP R81: reuse only the graph-selected next node. Live collision
		// avoidance below still executes on every movement update.
		if ( !NAVNEW_OBPGetCachedRouteStep( self, &bestNode ) )
		{
			obp_aiNpcRouteRebuilds++;
			bestNode = trap_Nav_GetBestPathBetweenEnts( self, self->NPC->goalEntity, NF_CLEAR_PATH );
			if ( bestNode != NODE_NONE )
			{
				NAVNEW_OBPStoreRouteStep( self, bestNode );
			}
		}

		//FIXME!!!!: this is making them wiggle back and forth between waypoints
		if ( bestNode == NODE_NONE )//!NAVNEW_GetWaypoints( self, qtrue ) )
		{//one of us didn't have a valid waypoint!
			NAVNEW_OBPInvalidateRouteStep( self );
			if ( self->waypoint == NODE_NONE )
			{//don't even try to find one again for a bit
				self->noWaypointTime = level.time + Q_irand( 500, 1500 );
			}
			if ( self->NPC->goalEntity->waypoint == NODE_NONE )
			{//don't even try to find one again for a bit
				self->NPC->goalEntity->noWaypointTime = level.time + Q_irand( 500, 1500 );
			}
			return WAYPOINT_NONE;
		}

		if ( self->NPC->goalEntity->noWaypointTime < level.time )
		{
			self->NPC->goalEntity->noWaypointTime = level.time + Q_irand( 500, 1500 );
		}
	}

	while( !foundClearPath )
	{
		inBestWP = inGoalWP = qfalse;
		/*
		bestNode = trap_Nav_GetBestNodeAltRoute( self->waypoint, self->NPC->goalEntity->waypoint, bestNode );
		*/

		if ( bestNode == WAYPOINT_NONE )
		{
			goto failed;
		}

		//see if we can get directly to the next node off bestNode en route to goal's node...
		//NOTE: shouldn't be necc. now
		/*
		int oldBestNode = bestNode;
		bestNode = NAV_TestBestNode( self, self->waypoint, bestNode, qtrue );//, self->NPC->goalEntity->waypoint );// 
		//NOTE: Guaranteed to return something
		if ( bestNode != oldBestNode )
		{//we were blocked somehow
			if ( setBlockedInfo )
			{
				self->NPC->aiFlags |= NPCAI_BLOCKED;
				trap_Nav_GetNodePosition( oldBestNode, NPCInfo->blockedDest );
			}
		}
		*/
		trap_Nav_GetNodePosition( bestNode, origin );
		/*
		if ( !goalWPFailed )
		{//we haven't already tried to go straight to goal or goal's wp
			if ( bestNode == self->NPC->goalEntity->waypoint )
			{//our bestNode is the goal's wp
				if ( NAV_HitNavGoal( self->r.currentOrigin, self->r.mins, self->r.maxs, origin, trap_Nav_GetNodeRadius( bestNode ), FlyingCreature( self ) ) )
				{//we're in the goal's wp
					inGoalWP = qtrue;
					//we're in the goalEntity's waypoint already
					//so head for the goalEntity since we know it's clear of architecture
					//FIXME: this is pretty stupid because the NPCs try to go straight
					//		towards their goal before then even try macro_nav...
					VectorCopy( self->NPC->goalEntity->r.currentOrigin, origin );
				}
			}
		}
		*/
		if ( !inGoalWP )
		{//not heading straight for goal
			if ( bestNode == self->waypoint )
			{//we know it's clear or architecture
				//trap_Nav_GetNodePosition( self->waypoint, origin );
				/*
				if ( NAV_HitNavGoal( self->r.currentOrigin, self->r.mins, self->r.maxs, origin, trap_Nav_GetNodeRadius( bestNode ), FlyingCreature( self ) ) )
				{//we're in the wp we're heading for already
					inBestWP = qtrue;
				}
				*/
			}
			else
			{//heading to an edge off our confirmed clear waypoint... make sure it's clear
				//it it's not, bestNode will fall back to our waypoint
				int oldBestNode = bestNode;
				bestNode = NAV_TestBestNode( self, self->waypoint, bestNode, qtrue );
				if ( bestNode == self->waypoint )
				{//we fell back to our waypoint, reset the origin
					self->NPC->aiFlags |= NPCAI_BLOCKED;
					trap_Nav_GetNodePosition( oldBestNode, NPCInfo->blockedDest );
					trap_Nav_GetNodePosition( bestNode, origin );
				}
			}
		}
		//Com_Printf( "goalwp = %d, mywp = %d, node = %d, origin = %s\n", self->NPC->goalEntity->waypoint, self->waypoint, bestNode, vtos(origin) );

		memcpy( &tempInfo, info, sizeof( tempInfo ) );
		VectorSubtract( origin, self->r.currentOrigin, tempInfo.direction );
		tempInfo.distance = VectorNormalize( tempInfo.direction );

		//NOTE: One very important thing NAVNEW_AvoidCollision does is
		//		it actually CHANGES the value of "direction" - it changes it to
		//		whatever dir you need to go in to avoid the obstacle...
		foundClearPath = NAVNEW_AvoidCollision( self, self->NPC->goalEntity, &tempInfo, setBlockedInfo, 5 );

		if (!foundClearPath && tempInfo.blocker && tempInfo.blocker->client && tempInfo.blocker->health > 0) {
			VectorClear(tempInfo.direction);
			*info = tempInfo;
			return bestNode;
		}
		if ( !foundClearPath )
		{//blocked by an ent
			if ( inGoalWP )
			{//we were heading straight for the goal, head for the goal's wp instead
				trap_Nav_GetNodePosition( bestNode, origin );
				foundClearPath = NAVNEW_AvoidCollision( self, self->NPC->goalEntity, &tempInfo, setBlockedInfo, 5 );
			}
		}

		if ( foundClearPath )
		{//clear!
			//If we got set to blocked, clear it
			NPC_ClearBlocked( self );
			//Take the dir
			memcpy( info, &tempInfo, sizeof( *info ) );
			if ( self->s.weapon == WP_SABER )
			{//jedi
				if ( info->direction[2] * info->distance > 64 )
				{
					self->NPC->aiFlags |= NPCAI_BLOCKED;
					VectorCopy( origin, NPCInfo->blockedDest );
					goto failed;
				}
			}
		}
		else
		{//blocked by ent!
			if ( setBlockedInfo )
			{
				self->NPC->aiFlags |= NPCAI_BLOCKED;
				trap_Nav_GetNodePosition( bestNode, NPCInfo->blockedDest );
			}
			//Only set blocked info first time
			setBlockedInfo = qfalse;

			if ( inGoalWP )
			{//we headed for our goal and failed and our goal's WP and failed
				if ( self->waypoint == self->NPC->goalEntity->waypoint )
				{//our waypoint is our goal's waypoint, nothing we can do
					//remember that this node is blocked
					trap_Nav_AddFailedNode( self, self->waypoint );
					goto failed;
				}
				else
				{//try going for our waypoint this time
					goalWPFailed = qtrue;
					inGoalWP = qfalse;
				}
			}
			else if ( bestNode != self->waypoint )
			{//we headed toward our next waypoint (instead of our waypoint) and failed
				if ( d_altRoutes.integer )
				{//mark this edge failed and try our waypoint
					//NOTE: don't assume there is something blocking the direct path
					//			between my waypoint and the bestNode... I could be off
					//			that path because of collision avoidance...
					if ( d_patched.integer &&//use patch-style navigation
 						( !trap_Nav_NodesAreNeighbors( self->waypoint, bestNode )
						|| NAVNEW_TestNodeConnectionBlocked( self->waypoint, bestNode, self, self->NPC->goalEntity->s.number, qfalse, qtrue ) ) )
					{//the direct path between these 2 nodes is blocked by an ent
						trap_Nav_AddFailedEdge( self->s.number, self->waypoint, bestNode );
					}
					bestNode = self->waypoint;
				}
				else
				{
					//we should stop
					goto failed;
				}
			}
			else 
			{//we headed for *our* waypoint and couldn't get to it
				if ( d_altRoutes.integer )
				{
					//remember that this node is blocked
					trap_Nav_AddFailedNode( self, self->waypoint );
					//Now we should get our waypoints again
					//FIXME: cache the trace-data for subsequent calls as only the route info would have changed
					//if ( (bestNode = trap_Nav_GetBestPathBetweenEnts( self, self->NPC->goalEntity, NF_CLEAR_PATH )) == NODE_NONE )//!NAVNEW_GetWaypoints( self, qfalse ) )
					{//one of our waypoints is WAYPOINT_NONE now
						goto failed;
					}
				}
				else
				{
					//we should stop
					goto failed;
				}
			}

			if ( ++numTries >= 10 )
			{
				goto failed;
			}
		}
	}

//finish:
	//Draw any debug info, if requested
	if ( NAVDEBUG_showEnemyPath )
	{
		vec3_t	dest, start;

		//Get the positions
		trap_Nav_GetNodePosition( self->NPC->goalEntity->waypoint, dest );
		trap_Nav_GetNodePosition( bestNode, start );

		//Draw the route
		G_DrawNode( start, NODE_START );
		if ( bestNode != self->waypoint )
		{
			vec3_t	wpPos;
			trap_Nav_GetNodePosition( self->waypoint, wpPos );
			G_DrawNode( wpPos, NODE_NAVGOAL );
		}
		G_DrawNode( dest, NODE_GOAL );
		G_DrawEdge( dest, self->NPC->goalEntity->r.currentOrigin, EDGE_PATH );
		G_DrawNode( self->NPC->goalEntity->r.currentOrigin, NODE_GOAL );
		trap_Nav_ShowPath( bestNode, self->NPC->goalEntity->waypoint );
	}

	self->NPC->shoveCount = 0;

	//let me keep this waypoint for a while
	if ( self->noWaypointTime < level.time )
	{
		self->noWaypointTime = level.time + Q_irand( 500, 1500 );
	}
	return bestNode;

failed:
	NAVNEW_OBPInvalidateRouteStep( self );
	//FIXME: What we should really do here is have a list of the goal's and our
	//		closest clearpath waypoints, ranked.  If the first set fails, try the rest
	//		until there are no alternatives.

	trap_Nav_GetNodePosition( self->waypoint, origin );

	//do this to avoid ping-ponging?
	return WAYPOINT_NONE;
	/*
	//this was causing ping-ponging
	if ( DistanceSquared( origin, self->r.currentOrigin ) < 16 )//woo, magic number
	{//We're right up on our waypoint, so that won't help, return none
		//Or maybe find the nextbest here?
		return WAYPOINT_NONE;
	}
	else
	{//Try going to our waypoint
		bestNode = self->waypoint;

		VectorSubtract( origin, self->r.currentOrigin, info.direction );
		VectorNormalize( info.direction );
	}
	
	goto finish;
	*/
}


//[CoOp]
extern qboolean NAV_DirSafe( gentity_t *self, vec3_t dir, float dist );
extern qboolean FlyingCreature( gentity_t *ent );
//defualt for float distScale = 1.0f
qboolean NAV_MoveDirSafe( gentity_t *self, usercmd_t *cmd, float distScale )
{//use your current ps's moveDir or construct one from your current ucmd and then
	//check to make sure we can move in that direction.
	vec3_t	moveDir;
 
	if ( !self || !self->client )
	{
		return qtrue;
	}
	if ( !self->client->ps.speed )
	{
		return qtrue;
	}
	if ( FlyingCreature( self ) )
	{
		return qtrue;
	}
	if ( VectorCompare( self->client->ps.moveDir, vec3_origin ) )
	{//no movedir, build from cmd
		vec3_t fwd, right, fwdAngs;
		if ( !cmd->forwardmove && !cmd->rightmove )
		{//not moving at all
			return qtrue;
		}
		VectorSet(fwdAngs, 0, self->r.currentAngles[YAW], 0);
		AngleVectors( fwdAngs, fwd, right, NULL );
		VectorScale( fwd, cmd->forwardmove, fwd );
		VectorScale( right, cmd->rightmove, right );
		VectorAdd( fwd, right, moveDir );
		VectorNormalize( moveDir );
	}
	else
	{
		VectorCopy( self->client->ps.moveDir, moveDir );
	}
	return (NAV_DirSafe( self, moveDir, (self->client->ps.speed/10.0f)*distScale ));
}
//[/CoOp]

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_g_navnew
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_g_navnew
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */

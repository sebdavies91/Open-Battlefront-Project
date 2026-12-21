#include "g_local.h"
#include "q_shared.h"
#include "botlib.h"
#include "ai_main.h"

float gWPRenderTime = 0;
float gDeactivated = 0;
float gBotEdit = 0;
int gWPRenderedFrame = 0;

wpobject_t *gWPArray[MAX_WPARRAY_SIZE];
int gWPNum = 0;

int gLastPrintedIndex = -1;

nodeobject_t nodetable[MAX_NODETABLE_SIZE];
int nodenum; //so we can connect broken trails

int gLevelFlags = 0;

/*
===========================
BotWaypoint_ResetMapState
===========================

The native game DLL can remain loaded while maps change.  gWPNum and the
companion waypoint globals therefore must be reset explicitly; clearing only
gWPArray[] leaves the next map starting at the previous map's index and makes
route scans grow across successive map cycles.
*/
void BotWaypoint_ResetMapState(void)
{
    memset(gWPArray, 0, sizeof(gWPArray));
    gWPNum = 0;
    gLevelFlags = 0;
    gLastPrintedIndex = -1;
    nodenum = 0;
    memset(nodetable, 0, sizeof(nodetable));
    gWPRenderTime = 0.0f;
    gDeactivated = 0.0f;
    gWPRenderedFrame = 0;
}

// Elevator detours may have to walk back to a junction before moving toward
// their destination again. A straight trail-distance score cannot represent
// that route and can silently choose a tail which uses the blocked lift.
// Search only the authored graph, omitting that waypoint throughout the path.
// These bounded scratch arrays are shared by sequential game-thread queries;
// they are not per-bot storage and do not consume a 64 KiB stack frame.
static int botDetourQueue[MAX_WPARRAY_SIZE];
static int botDetourParent[MAX_WPARRAY_SIZE];

static qboolean BotDetourNodeAllowed(const bot_state_t *bs, int index, int avoid)
{
	if (index < 0 || index >= gWPNum || index >= MAX_WPARRAY_SIZE || index == avoid ||
		!gWPArray[index] || !gWPArray[index]->inuse)
		return qfalse;
	const int flags = gWPArray[index]->flags;
	if (((flags & WPFLAG_REDONLY) && bs->cur_ps.persistant[PERS_TEAM] != TEAM_RED) ||
		((flags & WPFLAG_BLUEONLY) && bs->cur_ps.persistant[PERS_TEAM] != TEAM_BLUE))
		return qfalse;
	return qtrue;
}

static int BotDetourEdgeJump(const bot_state_t *bs, int from, int to,
	int jumpLevel, qboolean trail)
{
	const wpobject_t *source = gWPArray[from], *target = gWPArray[to];
	const int forbidden = to < from ? WPFLAG_ONEWAY_FWD : WPFLAG_ONEWAY_BACK;
	// Match waypoint-entry restrictions; on the linear trail also honor the
	// source's forbidden departure. Explicit neighbor edges remain directed.
	if ((target->flags & forbidden) || (trail && (source->flags & forbidden)))
		return -1;
	const float rise = target->origin[2] - source->origin[2];
	const qboolean jetpack = (bs->cur_ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK)) != 0;
#ifndef FORCEJUMP_INSTANTMETHOD
	// CalculateJumpRoutes leaves modest marked rises at forceJumpTo == 0.
	// WPConstantRoutine still turns a walker back when rise + 16 exceeds 64
	// without known levitation. Do not select a detour that it will reject.
	if ((target->flags & WPFLAG_JUMP) && rise > 48.0f && !jetpack &&
		!(bs->cur_ps.fd.forcePowersKnown & (1 << FP_LEVITATION)))
		return -1;
#endif
	if (jumpLevel == 999)
		jumpLevel = rise > 500.0f ? 3 : (rise > 256.0f ? 2 : 1);
	if (jumpLevel < 0 || jumpLevel >= NUM_FORCE_POWER_LEVELS)
		return -1;
	if (rise > 64.0f && target->forceJumpTo > jumpLevel)
		jumpLevel = target->forceJumpTo;
	if (jumpLevel < 0 || jumpLevel >= NUM_FORCE_POWER_LEVELS)
		return -1;
	return jumpLevel <= bs->cur_ps.fd.forcePowerLevel[FP_LEVITATION] || jetpack ? jumpLevel : -1;
}

// Reproduce the search's first admissible edge for a node pair. A route stores
// node indices, so a duplicate explicit link must not override a valid walking
// adjacency with a jump that the search never selected. Rechecking also rejects
// an edge whose flags/capability changed while the bot followed the route.
int BotWaypointRouteJumpLevel(const bot_state_t *bs, int from, int to)
{
	if (!bs || gWPNum < 1 || gWPNum > MAX_WPARRAY_SIZE || from == to ||
		!BotDetourNodeAllowed(bs, from, -1) || !BotDetourNodeAllowed(bs, to, -1))
		return -1;
	int jump;
	if ((to == from - 1 || to == from + 1) &&
		(jump = BotDetourEdgeJump(bs, from, to, 0, qtrue)) >= 0)
		return jump;
	const wpobject_t *wp = gWPArray[from];
	const int neighbors = wp->neighbornum < 0 ? 0 :
		(wp->neighbornum > MAX_NEIGHBOR_SIZE ? MAX_NEIGHBOR_SIZE : wp->neighbornum);
	for (int i = 0; i < neighbors; ++i)
		if (wp->neighbors[i].num == to &&
			(jump = BotDetourEdgeJump(bs, from, to, wp->neighbors[i].forceJumpTo, qfalse)) >= 0)
			return jump;
	return -1;
}

// Return the complete start-to-goal path, or zero without touching the output.
// At most MAX_WPARRAY_SIZE nodes and (MAX_NEIGHBOR_SIZE + 2) edges per node are
// visited. This is a rare timeout query, with no visibility or world traces;
// the caller checks its physical approach and normal movement checks each leg.
static qboolean BotDetourNodeMasked(int index, const unsigned int *mask)
{
	return mask && index >= 0 && index < MAX_WPARRAY_SIZE &&
		(mask[index >> 5] & (1U << (index & 31)));
}

static qboolean BotDetourEdgeBlocked(int from, int to, const int *blockedFrom,
	const int *blockedTo, int numBlocked)
{
	for (int i = 0; i < numBlocked; ++i)
		if (from == blockedFrom[i] && to == blockedTo[i]) return qtrue;
	return qfalse;
}

static int BotWaypointRouteSearch(const bot_state_t *bs, const int *starts,
	int numStarts, int goal, int avoid, const unsigned int *mask,
	const int *blockedFrom, const int *blockedTo, int numBlocked, int *route, int capacity)
{
	if (!bs || !starts || numStarts < 1 || numStarts > 16 || !route || capacity < 1 ||
		numBlocked < 0 || numBlocked > 16 || (numBlocked && (!blockedFrom || !blockedTo)) ||
		gWPNum < 1 || gWPNum > MAX_WPARRAY_SIZE || !BotDetourNodeAllowed(bs, goal, avoid) ||
		BotDetourNodeMasked(goal, mask))
		return 0;
	for (int i = 0; i < gWPNum; ++i)
		botDetourParent[i] = -1;
	int head = 0, tail = 0;
	// All physically checked approach candidates share one search. Trying a
	// separate full graph search for each blocked start multiplies work for
	// every bot in the same elevator queue, especially when no detour exists.
	for (int i = 0; i < numStarts; ++i) {
		const int start = starts[i];
		if (BotDetourNodeAllowed(bs, start, avoid) && !BotDetourNodeMasked(start, mask) &&
			botDetourParent[start] < 0) {
			botDetourQueue[tail++] = start;
			botDetourParent[start] = start;
		}
	}
	while (head < tail && botDetourParent[goal] < 0) {
		const int from = botDetourQueue[head++];
		const wpobject_t *wp = gWPArray[from];
		const int neighbors = wp->neighbornum < 0 ? 0 :
			(wp->neighbornum > MAX_NEIGHBOR_SIZE ? MAX_NEIGHBOR_SIZE : wp->neighbornum);
		for (int edge = 0; edge < neighbors + 2; ++edge) {
			const qboolean trail = edge < 2;
			const int to = edge == 0 ? from - 1 : edge == 1 ? from + 1 : wp->neighbors[edge - 2].num;
			const int jump = trail ? 0 : wp->neighbors[edge - 2].forceJumpTo;
			if (!BotDetourNodeAllowed(bs, to, avoid) || BotDetourNodeMasked(to, mask) || botDetourParent[to] >= 0 ||
				BotDetourEdgeJump(bs, from, to, jump, trail) < 0 ||
				BotDetourEdgeBlocked(from, to, blockedFrom, blockedTo, numBlocked))
				continue;
			botDetourParent[to] = from;
			botDetourQueue[tail++] = to;
		}
	}
	if (botDetourParent[goal] < 0)
		return 0;
	int count = 1;
	for (int node = goal; botDetourParent[node] != node; node = botDetourParent[node])
		++count;
	if (count > capacity)
		return 0;
	int node = goal;
	for (int i = count - 1; i >= 0; --i) {
		route[i] = node;
		node = botDetourParent[node];
	}
	return count;
}

int BotWaypointRouteAvoidingMask(const bot_state_t *bs, const int *starts,
	int numStarts, int goal, const unsigned int *mask, int *route, int capacity)
{
	return BotWaypointRouteSearch(bs, starts, numStarts, goal, -1, mask, NULL, NULL, 0, route, capacity);
}

// Timed congestion excludes directed sections, not their destination node.
// This permits another branch to reach the same goal from a different side.
int BotWaypointRouteAvoidingEdges(const bot_state_t *bs, const int *starts,
	int numStarts, int goal, const unsigned int *mask, const int *blockedFrom,
	const int *blockedTo, int numBlocked, int *route, int capacity)
{
	return BotWaypointRouteSearch(bs, starts, numStarts, goal, -1, mask,
		blockedFrom, blockedTo, numBlocked, route, capacity);
}

int BotWaypointRouteAvoidingStarts(const bot_state_t *bs, const int *starts,
	int numStarts, int goal, int avoid, int *route, int capacity)
{
	return BotWaypointRouteSearch(bs, starts, numStarts, goal, avoid, NULL, NULL, NULL, 0, route, capacity);
}

int BotWaypointRouteAvoiding(const bot_state_t *bs, int start, int goal,
	int avoid, int *route, int capacity)
{
	return BotWaypointRouteAvoidingStarts(bs, &start, 1, goal, avoid, route, capacity);
}

// Some multiplayer BSPs ship bot waypoints but an empty native NPC graph.
// Only dynamically owned squad slots may use this ground-only fallback. The
// runtime cache never changes a story goal, follow relationship or saved NPC
// structure; normal native movement remains the fallback if no route is proved.
#define SQUAD_ROUTE_POINTS 32
#define SQUAD_ROUTE_FAILURES 8
#define SQUAD_ROUTE_STALL_MS 5000
#define SQUAD_ROUTE_CONGESTION_MS 20000
typedef struct {
	gentity_t *entity, *owner;
	gclient_t *client;
	gNPC_t *npc;
	int generation, spawnCount, ownerSpawn, lastUse, retryAt, ownerCheck;
	int count, cursor, checkedPoint, checkedUntil, directUntil;
	int entryAfterIndex, exitAfterIndex, planStart, nextBlock, advanceWaitAt;
	int blockedFrom[SQUAD_ROUTE_FAILURES], blockedTo[SQUAD_ROUTE_FAILURES], blockedUntil[SQUAD_ROUTE_FAILURES];
	qboolean blockedSpatial[SQUAD_ROUTE_FAILURES];
	vec3_t blockedOrigin[SQUAD_ROUTE_FAILURES], blockedDirection[SQUAD_ROUTE_FAILURES];
	int progressAt, rerouteUntil;
	qboolean authoredStarted, nativeStarted, ownerLeg, aligningLeg, progressReached;
	float entryAfterDistance, exitAfterDistance, progressBest;
	vec3_t start, ownerOrigin, checkedOrigin, progressPoint;
	int points[SQUAD_ROUTE_POINTS];
} squadWaypointRoute_t;
static squadWaypointRoute_t squadWaypointRoutes[MAX_CLIENTS * 3];
static int squadWaypointMapTime, squadWaypointLastTime;

// Eligibility can change briefly during a script, ability or deliberate hold.
// Stop only its progress clock; keep a proved route and temporary edge memory.
static void SquadWaypointPauseProgress(gentity_t *self)
{
	if (!self || !self->client || !self->client->leader) return;
	const int owner = self->client->leader->s.number;
	if (owner < 0 || owner >= MAX_CLIENTS) return;
	for (int i = owner * 3; i < owner * 3 + 3; ++i) {
		squadWaypointRoute_t *route = &squadWaypointRoutes[i];
		if (route->entity == self && route->client == self->client && route->npc == self->NPC)
			route->progressAt = 0;
	}
}

static int SquadWaypointSlot(gentity_t *self)
{
	if (!self || !self->client || !self->NPC || !G_IsSquadTeamClass(self->client->NPC_class) ||
		!G_CrowdWalker(self) || self->NPC->behaviorState != BS_FOLLOW_LEADER ||
		(self->NPC->tempBehavior != BS_DEFAULT && self->NPC->tempBehavior != BS_FOLLOW_LEADER) ||
		trap_ICARUS_TaskIDPending(self, TID_MOVE_NAV))
		return -1;
	gentity_t *owner = self->client->leader;
	if (!owner || !owner->inuse || !owner->client || owner->health <= 0 ||
		owner->s.number < 0 || owner->s.number >= level.maxclients || owner->s.number >= MAX_CLIENTS ||
		owner->client->pers.connected != CON_CONNECTED || owner->client->sess.sessionTeam == TEAM_SPECTATOR ||
		self->originalactivator != owner || self->NPC->goalEntity != owner)
		return -1;
	if (owner->client->SquadTeam == self) return owner->s.number * 3;
	if (owner->client->SquadTeam2 == self) return owner->s.number * 3 + 1;
	if (owner->client->SquadTeam3 == self) return owner->s.number * 3 + 2;
	return -1;
}

static qboolean SquadWaypointNodeAllowed(const gentity_t *owner, int index)
{
	if (index < 0 || index >= gWPNum || index >= MAX_WPARRAY_SIZE ||
		!gWPArray[index] || !gWPArray[index]->inuse)
		return qfalse;
	const wpobject_t *wp = gWPArray[index];
	const int flags = wp->flags;
	return !wp->forceJumpTo && !(flags & (WPFLAG_JUMP | WPFLAG_WAITFORFUNC | WPFLAG_NOMOVEFUNC | WPFLAG_DUCK)) &&
		(!(flags & WPFLAG_REDONLY) || owner->client->sess.sessionTeam == TEAM_RED) &&
		(!(flags & WPFLAG_BLUEONLY) || owner->client->sess.sessionTeam == TEAM_BLUE);
}

static qboolean SquadWaypointGroundConnection(gentity_t *self, const vec3_t origin, const vec3_t target)
{
	if (DistanceSquared(origin, target) > 800.0f * 800.0f)
		return qfalse;
	vec3_t point, direction, endpoint;
	VectorCopy(origin, point);
	VectorSubtract(target, point, direction);
	direction[2] = 0;
	float remaining = VectorNormalize(direction);
	for (int segment = 0; remaining > 0 && segment < 5; ++segment) {
		const float distance = fminf(192, remaining);
		if (!G_FindGroundPathAt(self, point, direction, distance, STEPSIZE * 2, endpoint))
			return qfalse;
		VectorCopy(endpoint, point);
		remaining -= distance;
	}
	return remaining <= 0 && fabsf(point[2] - target[2]) <= STEPSIZE + 1.0f;
}

// A timed live-traffic failure can occur before reaching the first authored
// node, or while following a direct owner chord. Keep a short directed spatial
// section as well as an exact graph edge, so a farther start/exit cannot bypass
// the exclusion by immediately crossing that same crowded opening again.
static qboolean SquadWaypointSectionBlocked(const squadWaypointRoute_t *route,
	const vec3_t from, const vec3_t to)
{
	vec3_t travel;
	VectorSubtract(to, from, travel);
	for (int i = 0; i < SQUAD_ROUTE_FAILURES; ++i) {
		if (!route->blockedSpatial[i] || route->blockedUntil[i] <= level.time) continue;
		const float *forward = route->blockedDirection[i];
		const float toward = travel[0] * forward[0] + travel[1] * forward[1];
		if (toward <= 0.001f) continue; // leaving/backtracking stays available
		vec3_t offset, closest;
		VectorSubtract(from, route->blockedOrigin[i], offset);
		const float along = offset[0] * forward[0] + offset[1] * forward[1];
		if (along > 48 || along + toward < -48) continue;
		const float fraction = Com_Clamp(0, 1, -along / toward);
		VectorMA(offset, fraction, travel, closest);
		const float longitudinal = closest[0] * forward[0] + closest[1] * forward[1];
		const float lateral = closest[0] * closest[0] + closest[1] * closest[1] - longitudinal * longitudinal;
		if (lateral < 48 * 48 && fabsf(closest[2]) < 64) return qtrue;
	}
	return qfalse;
}

// Track progress to the active leg, not lateral shuffling. A new point only
// starts a fresh clock after reaching the previous leg, or after an
// explicitly selected timeout detour. Repeated index changes alone do not.
static void SquadWaypointProgressTarget(gentity_t *self, squadWaypointRoute_t *route,
	const vec3_t target, qboolean newDetour)
{
	const qboolean changed = DistanceSquared(route->progressPoint, target) > 1;
	if (route->progressAt && !newDetour && (!changed || !route->progressReached)) return;
	vec3_t offset;
	VectorCopy(target, route->progressPoint);
	VectorSubtract(target, self->r.currentOrigin, offset); offset[2] = 0;
	route->progressBest = VectorLength(offset);
	route->progressReached = qfalse;
	route->progressAt = level.time ? level.time : 1;
}

// A body can carry a little lateral momentum past a corner. If the authored
// edge itself remains supported, rejoin that edge through a proved short chord
// instead of repeatedly throwing away the route and reacquiring its last node.
static qboolean SquadWaypointRejoinLeg(gentity_t *self, squadWaypointRoute_t *route,
	vec3_t target, vec3_t direction, float *distance)
{
	if (!route->count || (!route->ownerLeg && !route->cursor)) return qfalse;
	const int from = route->points[route->ownerLeg ? route->cursor : route->cursor - 1];
	if (!SquadWaypointNodeAllowed(route->owner, from)) return qfalse;
	const float *start = gWPArray[from]->origin;
	if (SquadWaypointSectionBlocked(route, start, target) ||
		!SquadWaypointGroundConnection(self, start, target)) return qfalse;
	vec3_t leg, offset, rejoin;
	VectorSubtract(target, start, leg); VectorSubtract(self->r.currentOrigin, start, offset);
	const float length2 = leg[0] * leg[0] + leg[1] * leg[1];
	if (length2 < 1) return qfalse;
	const float length = sqrtf(length2);
	const float along = Com_Clamp(0, length, (offset[0] * leg[0] + offset[1] * leg[1]) / length);
	// Stay on this exact authored edge. A short forward bias avoids turning
	// the rejoin into a new stationary waypoint once its centerline is reached.
	const float fraction = fminf(1, (along + 32) / length);
	VectorMA(start, fraction, leg, rejoin);
	if (SquadWaypointSectionBlocked(route, self->r.currentOrigin, rejoin) ||
		!SquadWaypointGroundConnection(self, self->r.currentOrigin, rejoin)) return qfalse;
	VectorCopy(rejoin, target);
	VectorSubtract(target, self->r.currentOrigin, direction); direction[2] = 0;
	*distance = VectorNormalize(direction);
	return *distance > 1;
}

static qboolean SquadWaypointCommandSafe(gentity_t *self, const vec3_t direction)
{
	const playerState_t *ps = &self->client->ps;
	usercmd_t command = {0};
	command.forwardmove = 127; command.weapon = ps->weapon;
	const int baseSpeed = self->NPC->stats.runSpeed > ps->basespeed ? self->NPC->stats.runSpeed : ps->basespeed;
	const float speed = fmaxf(fmaxf(ps->speed,
		BG_CalculateClientSpeed(ps, &command, level.time, baseSpeed, qtrue)),
		sqrtf(ps->velocity[0] * ps->velocity[0] + ps->velocity[1] * ps->velocity[1]));
	const float dt = fminf(0.2f, fmaxf(0.001f, (level.time - ps->commandTime) * 0.001f));
	const float reach = fmaxf(32, speed * (dt + 1.0f / 6.0f) + 12);
	return reach <= 192 && G_CheckGroundPath(self, direction, reach, STEPSIZE * 2);
}

// A stationary failed search resumes with the next sixteen entries. All
// temporary bodies are ignored only by these geometry queries, never by Pmove.
static int SquadWaypointEntries(gentity_t *self, gentity_t *owner, squadWaypointRoute_t *route,
	qboolean exit, int *entries, qboolean *more)
{
	int nearest[16], count = 0;
	float distances[16];
	const float *origin = exit ? route->ownerOrigin : route->start;
	for (int i = 0; i < gWPNum; ++i) {
		if (!SquadWaypointNodeAllowed(owner, i)) continue;
		const float distance = DistanceSquared(origin, gWPArray[i]->origin);
		const float afterDistance = exit ? route->exitAfterDistance : route->entryAfterDistance;
		const int afterIndex = exit ? route->exitAfterIndex : route->entryAfterIndex;
		if (distance > 800.0f * 800.0f || distance < afterDistance ||
			(distance == afterDistance && i <= afterIndex) ||
			(count == 16 && distance >= distances[15]))
			continue;
		int slot = count < 16 ? count++ : 15;
		while (slot > 0 && distance < distances[slot - 1]) {
			nearest[slot] = nearest[slot - 1]; distances[slot] = distances[slot - 1]; --slot;
		}
		nearest[slot] = i; distances[slot] = distance;
	}
	int accepted = 0;
	for (int n = 0; n < count; ++n) {
		// The graph search is cheap; do not spend a physical proof on an
		// exit this entry cannot reach through ordinary authored edges.
		if (exit && botDetourParent[nearest[n]] < 0) continue;
		const vec3_t *point = &gWPArray[nearest[n]]->origin;
		if (!SquadWaypointSectionBlocked(route, exit ? *point : self->r.currentOrigin,
			exit ? owner->r.currentOrigin : *point) &&
			SquadWaypointGroundConnection(self, exit ? *point : self->r.currentOrigin,
			exit ? owner->r.currentOrigin : *point)) {
			entries[accepted++] = nearest[n];
			if (!exit) {
				// If this physically reachable entry is disconnected, continue
				// after it once every exit batch has been considered.
				route->entryAfterIndex = nearest[n]; route->entryAfterDistance = distances[n];
				*more = qtrue;
				return accepted;
			}
			*more = qtrue;
			return accepted;
		}
	}
	*more = count == 16;
	if (exit) {
		route->exitAfterIndex = count == 16 ? nearest[count - 1] : -1;
		route->exitAfterDistance = count == 16 ? distances[count - 1] : -1;
	} else {
		route->entryAfterIndex = count == 16 ? nearest[count - 1] : -1;
		route->entryAfterDistance = count == 16 ? distances[count - 1] : -1;
	}
	return accepted;
}

static void SquadWaypointSearch(gentity_t *owner, squadWaypointRoute_t *route, int start)
{
	for (int i = 0; i < gWPNum; ++i) botDetourParent[i] = -1;
	if (!SquadWaypointNodeAllowed(owner, start)) return;
	int head = 0, tail = 0;
	botDetourQueue[tail++] = start; botDetourParent[start] = start;
	while (head < tail) {
		const int from = botDetourQueue[head++];
		const wpobject_t *wp = gWPArray[from];
		const int neighbors = (int)Com_Clamp(0, MAX_NEIGHBOR_SIZE, wp->neighbornum);
		for (int edge = 0; edge < neighbors + 2; ++edge) {
			const qboolean trail = edge < 2;
			const int to = edge == 0 ? from - 1 : edge == 1 ? from + 1 : wp->neighbors[edge - 2].num;
			if (!SquadWaypointNodeAllowed(owner, to) || botDetourParent[to] >= 0 ||
				(!trail && wp->neighbors[edge - 2].forceJumpTo))
				continue;
			qboolean blocked = qfalse;
			for (int i = 0; i < SQUAD_ROUTE_FAILURES; ++i)
				if (route->blockedUntil[i] > level.time && from == route->blockedFrom[i] && to == route->blockedTo[i])
					{ blocked = qtrue; break; }
			if (blocked || SquadWaypointSectionBlocked(route, wp->origin, gWPArray[to]->origin)) continue;
			const int forbidden = to < from ? WPFLAG_ONEWAY_FWD : WPFLAG_ONEWAY_BACK;
			if ((gWPArray[to]->flags & forbidden) || (trail && (wp->flags & forbidden))) continue;
			botDetourParent[to] = from; botDetourQueue[tail++] = to;
		}
	}
}

static int SquadWaypointStore(squadWaypointRoute_t *route, int start, int goal)
{
	if (goal < 0 || botDetourParent[goal] < 0) return 0;
	int count = 0;
	for (int node = goal;; node = botDetourParent[node]) {
		botDetourQueue[count++] = node;
		if (node == start) break;
	}
	const int stored = count < SQUAD_ROUTE_POINTS ? count : SQUAD_ROUTE_POINTS;
	for (int i = 0; i < stored; ++i) route->points[i] = botDetourQueue[count - i - 1];
	return stored;
}

static void SquadWaypointRejectEdge(squadWaypointRoute_t *route, int from, int to)
{
	const int index = route->nextBlock;
	route->nextBlock = (route->nextBlock + 1) % SQUAD_ROUTE_FAILURES;
	route->blockedFrom[index] = from; route->blockedTo[index] = to;
	route->blockedUntil[index] = level.time + 5000;
	route->blockedSpatial[index] = qfalse;
	route->count = route->cursor = 0;
	route->ownerLeg = qfalse;
	route->planStart = -1;
	route->entryAfterIndex = route->exitAfterIndex = -1;
	route->entryAfterDistance = route->exitAfterDistance = -1;
	route->retryAt = level.time + 250;
	route->advanceWaitAt = 0;
}

/* A physical watchdog may prove a stall while the owner is moving or the
 * native graph returns zero. Reuse the same directed edge/spatial memory. */
static void SquadWaypointMarkPhysicalFailure(gentity_t *self, squadWaypointRoute_t *route,
    const vec3_t direction)
{
	const int block = route->nextBlock;
	const int from = route->ownerLeg && route->count ? route->points[route->cursor] :
		route->count && route->cursor ? route->points[route->cursor - 1] : -1;
	const int to = route->ownerLeg ? -1 : route->count ? route->points[route->cursor] : -1;
	SquadWaypointRejectEdge(route, from, to);
	route->blockedUntil[block] = level.time + SQUAD_ROUTE_CONGESTION_MS;
	route->blockedSpatial[block] = qtrue;
	VectorCopy(direction, route->blockedDirection[block]);
	VectorMA(self->r.currentOrigin, 48, direction, route->blockedOrigin[block]);
	// Use the actual nearby live blocker when one is present. The 48-unit
	// fallback bounds a local stalled opening even when avoidance has cleared
	// the immediate trace but the actor still makes no forward progress.
	vec3_t end; trace_t body;
	VectorMA(self->r.currentOrigin, 96, direction, end);
	trap_Trace(&body, self->r.currentOrigin, self->r.mins, self->r.maxs,
		end, self->s.number, CONTENTS_BODY);
	if ((body.startsolid || body.allsolid || body.fraction < 1) &&
		body.entityNum >= 0 && body.entityNum < ENTITYNUM_WORLD &&
		g_entities[body.entityNum].inuse && g_entities[body.entityNum].client &&
		g_entities[body.entityNum].health > 0)
		VectorCopy(g_entities[body.entityNum].r.currentOrigin, route->blockedOrigin[block]);
	route->rerouteUntil = level.time + SQUAD_ROUTE_CONGESTION_MS;
	route->directUntil = route->checkedUntil = route->progressAt = 0;
	route->retryAt = 0;
	VectorCopy(self->r.currentOrigin, route->start);
}

static void SquadWaypointCheckProgress(gentity_t *self, squadWaypointRoute_t *route)
{
	const float backup = (self->NPC->followDist > 0 ? self->NPC->followDist : 110) * 0.5f;
	if (DistanceSquared(self->r.currentOrigin, route->owner->r.currentOrigin) < backup * backup) {
		route->progressAt = 0;
		return; // native follow deliberately backs away only inside this distance
	}
	if (!route->progressAt) return;
	vec3_t direction;
	VectorSubtract(route->progressPoint, self->r.currentOrigin, direction);
	direction[2] = 0;
	const float remaining = VectorNormalize(direction);
	if (remaining < 32 && fabsf(route->progressPoint[2] - self->r.currentOrigin[2]) <= STEPSIZE * 2)
		route->progressReached = qtrue;
	if (remaining <= route->progressBest - 16) {
		route->progressBest = remaining;
		route->progressAt = level.time;
		return;
	}
	if (level.time - route->progressAt < SQUAD_ROUTE_STALL_MS) return;
	if (remaining < 1) {
		VectorSubtract(route->owner->r.currentOrigin, self->r.currentOrigin, direction);
		direction[2] = 0;
		if (VectorNormalize(direction) < 1) return;
	}
	SquadWaypointMarkPhysicalFailure(self, route, direction);
}

void NPC_SquadWaypointPhysicalStall(gentity_t *self, const vec3_t direction)
{
    const int slot = SquadWaypointSlot(self);
    if (slot < 0 || squadWaypointMapTime != level.startTime) return;
    squadWaypointRoute_t *route = &squadWaypointRoutes[slot];
    if (route->entity != self || route->owner != self->client->leader ||
        route->client != self->client || route->npc != self->NPC ||
        route->generation != self->s.userInt2 ||
        route->spawnCount != self->client->ps.persistant[PERS_SPAWN_COUNT] ||
        route->ownerSpawn != route->owner->client->ps.persistant[PERS_SPAWN_COUNT] ||
        !route->lastUse || level.time - route->lastUse > 1000 ||
        VectorLengthSquared(direction) < .001f) return;
    SquadWaypointMarkPhysicalFailure(self, route, direction);
}

// Native routing supplies its actual next node after selecting a route. This
// allows valid backtracking through a native graph to refresh forward progress
// without treating arbitrary sideways movement as an advancing route.
void NPC_SquadWaypointNativeStep(gentity_t *self, int waypoint)
{
	const int slot = SquadWaypointSlot(self);
	if (slot < 0) return;
	squadWaypointRoute_t *route = &squadWaypointRoutes[slot];
	if (route->entity != self || route->owner != self->client->leader ||
		route->lastUse != level.time || route->rerouteUntil > level.time) return;
	vec3_t target;
	const qboolean native = waypoint >= 0 && waypoint < trap_Nav_GetNumNodes();
	if (native) trap_Nav_GetNodePosition(waypoint, target);
	else VectorCopy(route->owner->r.currentOrigin, target);
	SquadWaypointProgressTarget(self, route, target, native && !route->nativeStarted);
	if (native) route->nativeStarted = qtrue;
}

// Return true only for a positively checked replacement. A failed search leaves
// normal native/local recovery available to the caller, including special moves.
qboolean NPC_SquadWaypointDirection(gentity_t *self, vec3_t direction, float *distance, qboolean nativeFailed)
{
	const int slot = SquadWaypointSlot(self);
	if (slot < 0 || gWPNum < 1 || gWPNum > MAX_WPARRAY_SIZE || gBotEdit) {
		SquadWaypointPauseProgress(self);
		return qfalse;
	}
	if (squadWaypointMapTime != level.startTime || level.time < squadWaypointLastTime) {
		memset(squadWaypointRoutes, 0, sizeof(squadWaypointRoutes));
		squadWaypointMapTime = level.startTime;
	}
	squadWaypointLastTime = level.time;
	gentity_t *owner = self->client->leader;
	squadWaypointRoute_t *route = &squadWaypointRoutes[slot];
	if (route->entity != self || route->owner != owner || route->client != self->client || route->npc != self->NPC ||
		route->generation != self->s.userInt2 || route->spawnCount != self->client->ps.persistant[PERS_SPAWN_COUNT] ||
		route->ownerSpawn != owner->client->ps.persistant[PERS_SPAWN_COUNT] ||
		(route->lastUse && level.time - route->lastUse > 1000)) {
		memset(route, 0, sizeof(*route));
		route->entity = self; route->owner = owner; route->client = self->client; route->npc = self->NPC;
		route->generation = self->s.userInt2; route->spawnCount = self->client->ps.persistant[PERS_SPAWN_COUNT];
		route->ownerSpawn = owner->client->ps.persistant[PERS_SPAWN_COUNT];
		route->entryAfterIndex = route->exitAfterIndex = route->planStart = -1;
		route->entryAfterDistance = route->exitAfterDistance = -1;
		VectorCopy(self->r.currentOrigin, route->start);
		VectorCopy(owner->r.currentOrigin, route->ownerOrigin);
	}
	// Normal following requests a move every FRAMETIME (or more often). A
	// missed behavior interval is not attempted travel: exclude that pause
	// from the timeout, including short freezes below the cache reset window.
	if (route->progressAt && route->lastUse && level.time - route->lastUse > FRAMETIME)
		route->progressAt += level.time - route->lastUse - FRAMETIME;
	route->lastUse = level.time;
	if (level.time >= route->ownerCheck) {
		route->ownerCheck = level.time + 500 + slot % 101;
		if (DistanceSquared(owner->r.currentOrigin, route->ownerOrigin) > 128 * 128) {
			route->count = route->cursor = route->retryAt = 0;
			route->checkedUntil = route->advanceWaitAt = 0;
			route->progressAt = route->directUntil = 0;
			route->authoredStarted = route->nativeStarted = route->ownerLeg = qfalse;
            /* The owner moving is not evidence that the follower's blocked
             * opening cleared. Keep directed exclusions until their expiry. */
			route->entryAfterIndex = route->exitAfterIndex = route->planStart = -1;
			route->entryAfterDistance = route->exitAfterDistance = -1;
			VectorCopy(self->r.currentOrigin, route->start);
			VectorCopy(owner->r.currentOrigin, route->ownerOrigin);
		}
		if (route->rerouteUntil <= level.time &&
			SquadWaypointGroundConnection(self, self->r.currentOrigin, owner->r.currentOrigin)) {
			route->count = route->cursor = 0;
			route->ownerLeg = qfalse;
			route->checkedUntil = route->advanceWaitAt = 0;
			route->directUntil = level.time + 500;
		}
	}
	SquadWaypointCheckProgress(self, route);
	if (!nativeFailed && trap_Nav_GetNumNodes() > 0 && route->rerouteUntil <= level.time)
		return qfalse;
	if (route->directUntil > level.time) {
		VectorSubtract(owner->r.currentOrigin, self->r.currentOrigin, direction);
		direction[2] = 0; *distance = VectorNormalize(direction);
		if (SquadWaypointCommandSafe(self, direction)) {
			SquadWaypointProgressTarget(self, route, owner->r.currentOrigin, qfalse);
			return qtrue;
		}
		route->directUntil = 0;
	}
	if (!route->count) {
		if (route->retryAt > level.time) return qfalse;
		route->retryAt = level.time + 750 + slot % 151;
		if (DistanceSquared(route->start, self->r.currentOrigin) >= 16 * 16) {
			route->entryAfterIndex = route->exitAfterIndex = route->planStart = -1;
			route->entryAfterDistance = route->exitAfterDistance = -1;
			VectorCopy(self->r.currentOrigin, route->start);
		}
		int entries[16], exits[16];
		qboolean more;
		if (route->planStart < 0) {
			if (!SquadWaypointEntries(self, owner, route, qfalse, entries, &more)) return qfalse;
			route->planStart = entries[0];
		}
		SquadWaypointSearch(owner, route, route->planStart);
		const int exitCount = SquadWaypointEntries(self, owner, route, qtrue, exits, &more);
		route->count = exitCount ? SquadWaypointStore(route, route->planStart, exits[0]) : 0;
		route->cursor = 0; route->ownerLeg = qfalse;
		route->checkedUntil = route->advanceWaitAt = 0;
		if (!route->count) {
			if (!more) route->planStart = -1;
			return qfalse;
		}
		route->entryAfterIndex = route->exitAfterIndex = route->planStart = -1;
		route->entryAfterDistance = route->exitAfterDistance = -1;
	}
	int index = route->points[route->cursor];
	if (!SquadWaypointNodeAllowed(owner, index)) { route->count = 0; return qfalse; }
	vec3_t target;
	VectorCopy(route->ownerLeg ? owner->r.currentOrigin : gWPArray[index]->origin, target);
	VectorSubtract(target, self->r.currentOrigin, direction);
	direction[2] = 0; *distance = VectorNormalize(direction);
	if (!route->ownerLeg && *distance < 32 && fabsf(target[2] - self->r.currentOrigin[2]) <= STEPSIZE * 2) {
		const qboolean last = route->cursor + 1 >= route->count;
		const int next = last ? -1 : route->points[route->cursor + 1];
		const qboolean nextAllowed = last || SquadWaypointNodeAllowed(owner, next);
		const float *nextOrigin = last ? owner->r.currentOrigin : nextAllowed ? gWPArray[next]->origin : target;
		if (nextAllowed &&
			!SquadWaypointSectionBlocked(route, self->r.currentOrigin, nextOrigin) &&
			SquadWaypointGroundConnection(self, self->r.currentOrigin, nextOrigin)) {
			if (last) route->ownerLeg = qtrue;
			else { ++route->cursor; index = next; }
			route->checkedUntil = route->advanceWaitAt = 0;
			VectorCopy(nextOrigin, target);
			VectorSubtract(target, self->r.currentOrigin, direction);
			direction[2] = 0; *distance = VectorNormalize(direction);
		} else {
			if (!route->advanceWaitAt) route->advanceWaitAt = level.time;
			// Prove the final owner chord too. Returning early at the final
			// authored node would reacquire that same node on every update,
			// preventing an excluded goal from being approached on its far side.
			if (*distance < 8 || level.time - route->advanceWaitAt >= 750 ||
				(!last && !SquadWaypointNodeAllowed(owner, next)) ||
				!SquadWaypointGroundConnection(self, target, nextOrigin)) {
				SquadWaypointRejectEdge(route, index, next);
				return qfalse;
			}
		}
	}
	// Steering may briefly rejoin a supported edge. Keep progress measured
	// against its fixed authored endpoint, not the moving alignment point.
	vec3_t progressTarget;
	VectorCopy(target, progressTarget);
	if (route->aligningLeg || route->checkedUntil <= level.time || route->checkedPoint != index ||
		DistanceSquared(route->checkedOrigin, self->r.currentOrigin) > 64 * 64) {
		route->aligningLeg = qfalse;
		if (!SquadWaypointGroundConnection(self, self->r.currentOrigin, target)) {
			if (SquadWaypointRejoinLeg(self, route, target, direction, distance)) {
				route->aligningLeg = qtrue;
			} else {
				if (route->ownerLeg) {
					SquadWaypointRejectEdge(route, index, -1);
				} else if (route->cursor) {
					SquadWaypointRejectEdge(route, route->points[route->cursor - 1], index);
				}
				route->count = 0; return qfalse;
			}
		}
		route->checkedPoint = index; route->checkedUntil = level.time + 250;
		VectorCopy(self->r.currentOrigin, route->checkedOrigin);
	}
	if (!SquadWaypointSectionBlocked(route, self->r.currentOrigin, target) &&
		SquadWaypointCommandSafe(self, direction)) {
		SquadWaypointProgressTarget(self, route, progressTarget, !route->authoredStarted);
		route->authoredStarted = qtrue;
		return qtrue;
	}
	return qfalse;
}


// A follower can be stranded between authored nodes when both navigation
// graphs reject their approach. Do not lose that movement request before the
// bounded local crowd planner has a chance to observe the stall and prove a
// supported route. This is only an owned, autonomous squad following its real
// leader; scripts, deliberate orders, vehicles and ability moves retain control.
extern qboolean G_CrowdGroundGoalFits(const vec3_t origin, const vec3_t goal);
qboolean NPC_SquadWaypointRecovery(gentity_t *self, vec3_t direction, float *distance)
{
	const int slot = SquadWaypointSlot(self);
	if (slot < 0 || gBotEdit || self->client->pers.cmd.upmove > 0 ||
		(self->client->ps.pm_time > 0 && (self->client->ps.pm_flags &
			(PMF_TIME_KNOCKBACK | PMF_TIME_NOFRICTION | PMF_TIME_WATERJUMP))))
		return qfalse;
	// A proved leg, an unfinished exit search, or an active directed
	// congestion exclusion still belongs to waypoint recovery. A temporary
	// zero result does not mean that no route owns this movement request.
	const squadWaypointRoute_t *route = &squadWaypointRoutes[slot];
	if (route->lastUse == level.time && (route->count || route->planStart >= 0 ||
		route->rerouteUntil > level.time))
		return qfalse;
	if (!G_CrowdGroundGoalFits(self->client->ps.origin, self->client->leader->r.currentOrigin))
		return qfalse;
	vec3_t desired;
	VectorSubtract(self->client->leader->r.currentOrigin, self->r.currentOrigin, desired);
	desired[2] = 0;
	*distance = VectorNormalize(desired);
	if (*distance < 1)
		return qfalse;
	return G_CrowdAvoidMove(self, desired, self->client->leader->r.currentOrigin, direction);
}


char *GetFlagStr( int flags )
{
	char *flagstr;
	int i;

	flagstr = (char *)B_TempAlloc(128);
	i = 0;

	if (!flags)
	{
		Q_strncpyz(flagstr, "none", 128);
		goto fend;
	}

	if (flags & WPFLAG_JUMP)
	{
		flagstr[i] = 'j';
		i++;
	}

	if (flags & WPFLAG_DUCK)
	{
		flagstr[i] = 'd';
		i++;
	}

	if (flags & WPFLAG_SNIPEORCAMPSTAND)
	{
		flagstr[i] = 'c';
		i++;
	}

	if (flags & WPFLAG_WAITFORFUNC)
	{
		flagstr[i] = 'f';
		i++;
	}

	if (flags & WPFLAG_SNIPEORCAMP)
	{
		flagstr[i] = 's';
		i++;
	}

	if (flags & WPFLAG_ONEWAY_FWD)
	{
		flagstr[i] = 'x';
		i++;
	}

	if (flags & WPFLAG_ONEWAY_BACK)
	{
		flagstr[i] = 'y';
		i++;
	}

	if (flags & WPFLAG_GOALPOINT)
	{
		flagstr[i] = 'g';
		i++;
	}

	if (flags & WPFLAG_NOVIS)
	{
		flagstr[i] = 'n';
		i++;
	}

	if (flags & WPFLAG_NOMOVEFUNC)
	{
		flagstr[i] = 'm';
		i++;
	}

	//[TABBot]
	if (flags & WPFLAG_DESTROY_FUNCBREAK)
	{
		flagstr[i] = 'q';
		i++;
	}

	if (flags & WPFLAG_REDONLY)
	{
		flagstr[i] = 'r';
		i++;
	}

	if (flags & WPFLAG_BLUEONLY)
	{
		flagstr[i] = 'b';
		i++;
	}

	if (flags & WPFLAG_FORCEPUSH)
	{
		flagstr[i] = 'p';
		i++;
	}

	if (flags & WPFLAG_FORCEPULL)
	{
		flagstr[i] = 'o';
		i++;
	}
	//[/TABBot]

	if (flags & WPFLAG_RED_FLAG)
	{
		if (i)
		{
			flagstr[i] = ' ';
			i++;
		}
		flagstr[i] = 'r';
		i++;
		flagstr[i] = 'e';
		i++;
		flagstr[i] = 'd';
		i++;
		flagstr[i] = ' ';
		i++;
		flagstr[i] = 'f';
		i++;
		flagstr[i] = 'l';
		i++;
		flagstr[i] = 'a';
		i++;
		flagstr[i] = 'g';
		i++;
	}

	if (flags & WPFLAG_BLUE_FLAG)
	{
		if (i)
		{
			flagstr[i] = ' ';
			i++;
		}
		flagstr[i] = 'b';
		i++;
		flagstr[i] = 'l';
		i++;
		flagstr[i] = 'u';
		i++;
		flagstr[i] = 'e';
		i++;
		flagstr[i] = ' ';
		i++;
		flagstr[i] = 'f';
		i++;
		flagstr[i] = 'l';
		i++;
		flagstr[i] = 'a';
		i++;
		flagstr[i] = 'g';
		i++;
	}

	if (flags & WPFLAG_SIEGE_IMPERIALOBJ)
	{
		if (i)
		{
			flagstr[i] = ' ';
			i++;
		}
		flagstr[i] = 's';
		i++;
		flagstr[i] = 'a';
		i++;
		flagstr[i] = 'g';
		i++;
		flagstr[i] = 'a';
		i++;
		flagstr[i] = '_';
		i++;
		flagstr[i] = 'i';
		i++;
		flagstr[i] = 'm';
		i++;
		flagstr[i] = 'p';
		i++;
	}

	if (flags & WPFLAG_SIEGE_REBELOBJ)
	{
		if (i)
		{
			flagstr[i] = ' ';
			i++;
		}
		flagstr[i] = 's';
		i++;
		flagstr[i] = 'a';
		i++;
		flagstr[i] = 'g';
		i++;
		flagstr[i] = 'a';
		i++;
		flagstr[i] = '_';
		i++;
		flagstr[i] = 'r';
		i++;
		flagstr[i] = 'e';
		i++;
		flagstr[i] = 'b';
		i++;
	}

	flagstr[i] = '\0';

	if (i == 0)
	{
		Q_strncpyz(flagstr, "unknown", 128);
	}

fend:
	return flagstr;
}

void G_TestLine(vec3_t start, vec3_t end, int color, int time)
{
	gentity_t *te;

	te = G_TempEntity( start, EV_TESTLINE );
	VectorCopy(start, te->s.origin);
	VectorCopy(end, te->s.origin2);
	te->s.time2 = time;
	te->s.weapon = color;
	te->r.svFlags |= SVF_BROADCAST;
}


//[BotTweaks]
extern vmCvar_t bot_wp_editornumber;
//[/BotTweaks]
//[CoOpEditor]
void AutosaveRender();
void SpawnPointRender();
//[/CoOpEditor]
void BotWaypointRender(void)
{
	int i, n;
	int inc_checker;
	int bestindex;
	int gotbestindex;
	float bestdist;
	float checkdist;
	gentity_t *plum;
	gentity_t *viewent;
	char *flagstr;
	vec3_t a;

	if (!gBotEdit)
	{
		return;
	}

	bestindex = 0;

	//[BotTweaks]
	//update the bot editor number so we know who to send this stuff to.	
	trap_Cvar_Update(&bot_wp_editornumber);

	if(bot_wp_editornumber.integer < 0)
	{//noone is currently set to be the editor.  Don't render anything.
		return;
	}
	//[/BotTweaks]

	if (gWPRenderTime > level.time)
	{
		goto checkprint;
	}

	gWPRenderTime = level.time + 100;

	i = gWPRenderedFrame;
	inc_checker = gWPRenderedFrame;

	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse)
		{
			plum = G_TempEntity( gWPArray[i]->origin, EV_SCOREPLUM );
			plum->r.svFlags |= SVF_BROADCAST;
			plum->s.time = i;
			//[BotTweaks]
			//display the bot editor information to whoever is set to doing the waypoint editting.
			plum->s.otherEntityNum = bot_wp_editornumber.integer;
			//[/BotTweaks]
			
			n = 0;

			while (n < gWPArray[i]->neighbornum)
			{
				const int nei = gWPArray[i]->neighbors[n].num;
				if (gWPArray[i]->neighbors[n].forceJumpTo && nei >= 0 && nei < MAX_WPARRAY_SIZE && gWPArray[nei])
				{
					G_TestLine(gWPArray[i]->origin, gWPArray[nei]->origin, 0x0000ff, 5000);
				}
				n++;
			}

			gWPRenderedFrame++;
		}
		else
		{
			gWPRenderedFrame = 0;
			break;
		}

		if ((i - inc_checker) > 4)
		{
			break; //don't render too many at once
		}
		i++;
	}

	if (i >= gWPNum)
	{
		//[CoOpEditor]
		//don't pause between scans to allow the autosave/spawnpoint renders to work constantly.
		//gWPRenderTime = level.time + 1500; //wait a bit after we finish doing the whole trail
		//[/CoOpEditor]
		gWPRenderedFrame = 0;
	}

	//[CoOpEditor]
	//render 
	AutosaveRender();
	SpawnPointRender();
	//[/CoOpEditor]

checkprint:

	if (!bot_wp_info.value)
	{
		return;
	}

	//[BotTweaks]
	//display the bot editor information to whoever is set to doing the waypoint editting.
	viewent = &g_entities[bot_wp_editornumber.integer];
	//viewent = &g_entities[0]; //only show info to the first client
	//[/BotTweaks]

	if (!viewent || !viewent->client)
	{ //client isn't in the game yet?
		return;
	}

	bestdist = 256; //max distance for showing point info
	gotbestindex = 0;

	i = 0;

	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse)
		{
			VectorSubtract(viewent->client->ps.origin, gWPArray[i]->origin, a);

			checkdist = VectorLength(a);

			if (checkdist < bestdist)
			{
				bestdist = checkdist;
				bestindex = i;
				gotbestindex = 1;
			}
		}
		i++;
	}

	if (gotbestindex && bestindex != gLastPrintedIndex)
	{
		flagstr = GetFlagStr(gWPArray[bestindex]->flags);
		gLastPrintedIndex = bestindex;
		//[BotTweaks]
		//this needs to be send to the approprate client instead of the server.
		trap_SendServerCommand( bot_wp_editornumber.integer, va("print \" %s Waypoint %i\nFlags - %i (%s) (w%f)\nOrigin - (%i %i %i)\n", S_COLOR_YELLOW, (int)(gWPArray[bestindex]->index), (int)(gWPArray[bestindex]->flags), flagstr, gWPArray[bestindex]->weight, (int)(gWPArray[bestindex]->origin[0]), (int)(gWPArray[bestindex]->origin[1]), (int)(gWPArray[bestindex]->origin[2])));
		//G_Printf(S_COLOR_YELLOW "Waypoint %i\nFlags - %i (%s) (w%f)\nOrigin - (%i %i %i)\n", (int)(gWPArray[bestindex]->index), (int)(gWPArray[bestindex]->flags), flagstr, gWPArray[bestindex]->weight, (int)(gWPArray[bestindex]->origin[0]), (int)(gWPArray[bestindex]->origin[1]), (int)(gWPArray[bestindex]->origin[2]));
		//[/BotTweaks]
		//GetFlagStr allocates 128 bytes for this, if it's changed then obviously this must be as well
		B_TempFree(128); //flagstr

		plum = G_TempEntity( gWPArray[bestindex]->origin, EV_SCOREPLUM );
		plum->r.svFlags |= SVF_BROADCAST;
		plum->s.time = bestindex; //render it once
	}
	else if (!gotbestindex)
	{
		gLastPrintedIndex = -1;
	}
}

void TransferWPData(int from, int to)
{
	// Check if 'from' index is valid (non-NULL)
	if (!gWPArray[from])
	{
		G_Printf(S_COLOR_RED "ERROR: 'gWPArray[from]' is NULL. Cannot transfer data.\n");
		return;  // Return early as there's nothing to transfer
	}

	// Ensure 'to' is valid and allocate memory if needed
	if (!gWPArray[to])
	{
		gWPArray[to] = (wpobject_t*)B_Alloc(sizeof(wpobject_t));  // Allocating memory for 'to'
	}

	// If memory allocation for 'to' failed, log an error and return
	if (!gWPArray[to])
	{
		G_Printf(S_COLOR_RED "FATAL ERROR: Could not allocate memory for waypoint 'to'\n");
		return;  // Return early since we cannot proceed without memory
	}

	// Now transfer data from 'from' to 'to'
	gWPArray[to]->flags = gWPArray[from]->flags;
	gWPArray[to]->weight = gWPArray[from]->weight;
	gWPArray[to]->associated_entity = gWPArray[from]->associated_entity;
	gWPArray[to]->disttonext = gWPArray[from]->disttonext;
	gWPArray[to]->forceJumpTo = gWPArray[from]->forceJumpTo;
	gWPArray[to]->index = to;
	gWPArray[to]->inuse = gWPArray[from]->inuse;
	VectorCopy(gWPArray[from]->origin, gWPArray[to]->origin);
}



void CreateNewWP(vec3_t origin, int flags)
{
	// Check if we've hit the waypoint limit
	if (gWPNum >= MAX_WPARRAY_SIZE)
	{
		if (!g_RMG.integer)
		{
			G_Printf(S_COLOR_YELLOW "Warning: Waypoint limit hit (%i)\n", MAX_WPARRAY_SIZE);
		}
		return;  // Return early to avoid further processing
	}

	// Allocate memory for the waypoint if not already allocated
	if (!gWPArray[gWPNum])
	{
		gWPArray[gWPNum] = (wpobject_t*)B_Alloc(sizeof(wpobject_t));  // Allocate memory
	}

	// Check if the memory allocation failed
	if (!gWPArray[gWPNum])
	{
		G_Printf(S_COLOR_RED "ERROR: Could not allocate memory for waypoint at index %i\n", gWPNum);
		return;  // Return early as we cannot proceed without memory
	}

	// Initialize the waypoint object after successful allocation
	gWPArray[gWPNum]->flags = flags;
	gWPArray[gWPNum]->weight = 0; // To be calculated elsewhere
	gWPArray[gWPNum]->associated_entity = ENTITYNUM_NONE; // Set elsewhere
	gWPArray[gWPNum]->forceJumpTo = 0;
	gWPArray[gWPNum]->disttonext = 0; // To be calculated elsewhere
	gWPArray[gWPNum]->index = gWPNum;
	gWPArray[gWPNum]->inuse = 1;

	// Copy the origin to the waypoint object
	VectorCopy(origin, gWPArray[gWPNum]->origin);

	// Increment the waypoint index counter
	gWPNum++;
}


void CreateNewWP_FromObject(wpobject_t* wp)
{
	int i;

	// Check if we've hit the waypoint limit
	if (gWPNum >= MAX_WPARRAY_SIZE)
	{
		return;
	}

	// Ensure 'gWPArray[gWPNum]' is allocated
	if (!gWPArray[gWPNum])
	{
		gWPArray[gWPNum] = (wpobject_t*)B_Alloc(sizeof(wpobject_t));  // Try to allocate memory
	}

	// If memory allocation failed, return early
	if (!gWPArray[gWPNum])
	{
		G_Printf(S_COLOR_RED "ERROR: Could not allocate memory for waypoint at index %i\n", gWPNum);
		return;  // Return early since we can't proceed without memory
	}

	// Initialize the waypoint object after successful allocation
	gWPArray[gWPNum]->flags = wp->flags;
	gWPArray[gWPNum]->weight = wp->weight;
	gWPArray[gWPNum]->associated_entity = wp->associated_entity;
	gWPArray[gWPNum]->disttonext = wp->disttonext;
	gWPArray[gWPNum]->forceJumpTo = wp->forceJumpTo;
	gWPArray[gWPNum]->index = gWPNum;
	gWPArray[gWPNum]->inuse = 1;
	VectorCopy(wp->origin, gWPArray[gWPNum]->origin);
	gWPArray[gWPNum]->neighbornum = wp->neighbornum;

	// Copy neighbors' data
	i = wp->neighbornum - 1;
	while (i >= 0)
	{
		gWPArray[gWPNum]->neighbors[i].num = wp->neighbors[i].num;
		gWPArray[gWPNum]->neighbors[i].forceJumpTo = wp->neighbors[i].forceJumpTo;
		i--;
	}

	// Check if this waypoint has a red or blue flag
	if (gWPArray[gWPNum]->flags & WPFLAG_RED_FLAG)
	{
		flagRed = gWPArray[gWPNum];
		oFlagRed = flagRed;
	}
	else if (gWPArray[gWPNum]->flags & WPFLAG_BLUE_FLAG)
	{
		flagBlue = gWPArray[gWPNum];
		oFlagBlue = flagBlue;
	}

	// Increment the waypoint counter
	gWPNum++;
}


void RemoveWP(void)
{
	if (gWPNum <= 0)
	{
		return;
	}

	gWPNum--;

	if (!gWPArray[gWPNum] || !gWPArray[gWPNum]->inuse)
	{
		return;
	}

	//B_Free((wpobject_t *)gWPArray[gWPNum]);
	if (gWPArray[gWPNum])
	{
		memset( gWPArray[gWPNum], 0, sizeof(*gWPArray[gWPNum]) );
	}

	//gWPArray[gWPNum] = NULL;

	if (gWPArray[gWPNum])
	{
		gWPArray[gWPNum]->inuse = 0;
	}
}

void RemoveAllWP(void)
{
	while(gWPNum) {
		RemoveWP();
	}
}

void RemoveWP_InTrail(int afterindex)
{
	int foundindex;
	int foundanindex;
	int didchange;
	int i;

	foundindex = 0;
	foundanindex = 0;
	didchange = 0;
	i = 0;

	if (afterindex < 0 || afterindex >= gWPNum)
	{
		G_Printf(S_COLOR_YELLOW "Waypoint number %i does not exist\n", afterindex);
		return;
	}

	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse && gWPArray[i]->index == afterindex)
		{
			foundindex = i;
			foundanindex = 1;
			break;
		}

		i++;
	}

	if (!foundanindex)
	{
		G_Printf(S_COLOR_YELLOW "Waypoint index %i should exist, but does not (?)\n", afterindex);
		return;
	}

	i = 0;

	while (i <= gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->index == foundindex)
		{
			//B_Free(gWPArray[i]);

			//Keep reusing the memory
			memset( gWPArray[i], 0, sizeof(*gWPArray[i]) );

			//gWPArray[i] = NULL;
			gWPArray[i]->inuse = 0;
			didchange = 1;
		}
		else if (gWPArray[i] && didchange)
		{
			TransferWPData(i, i-1);
			//B_Free(gWPArray[i]);

			//Keep reusing the memory
			memset( gWPArray[i], 0, sizeof(*gWPArray[i]) );

			//gWPArray[i] = NULL;
			gWPArray[i]->inuse = 0;
		}

		i++;
	}
	gWPNum--;
}

int CreateNewWP_InTrail(vec3_t origin, int flags, int afterindex)
{
	int foundindex;
	int foundanindex;
	int i;

	foundindex = 0;
	foundanindex = 0;
	i = 0;

	// Check if we've hit the waypoint limit
	if (gWPNum >= MAX_WPARRAY_SIZE)
	{
		if (!g_RMG.integer)
		{
			G_Printf(S_COLOR_YELLOW "Warning: Waypoint limit hit (%i)\n", MAX_WPARRAY_SIZE);
		}
		return 0;
	}

	// Check if 'afterindex' is valid
	if (afterindex < 0 || afterindex >= gWPNum)
	{
		G_Printf(S_COLOR_YELLOW "Waypoint number %i does not exist\n", afterindex);
		return 0;
	}

	// Find the waypoint with the given 'afterindex'
	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse && gWPArray[i]->index == afterindex)
		{
			foundindex = i;
			foundanindex = 1;
			break;
		}
		i++;
	}

	if (!foundanindex)
	{
		G_Printf(S_COLOR_YELLOW "Waypoint index %i should exist, but does not (?)\n", afterindex);
		return 0;
	}

	// Start from the end of the array and shift data
	i = gWPNum - 1; // Start from the last valid index

	// Shift waypoints to make space for the new waypoint
	while (i >= 0)
	{
		if (gWPArray[i] && gWPArray[i]->inuse && gWPArray[i]->index != foundindex)
		{
			if (i + 1 < MAX_WPARRAY_SIZE)  // Ensure we don't go out of bounds
			{
				TransferWPData(i, i + 1);
			}
		}
		else if (gWPArray[i] && gWPArray[i]->inuse && gWPArray[i]->index == foundindex)
		{
			i++;

			if (i < MAX_WPARRAY_SIZE)  // Ensure we don't go out of bounds
			{
				if (!gWPArray[i])
				{
					gWPArray[i] = (wpobject_t*)B_Alloc(sizeof(wpobject_t));
				}

				// Check memory allocation
				if (!gWPArray[i])
				{
					G_Printf(S_COLOR_RED "ERROR: Could not allocate memory for waypoint at index %i\n", i);
					return 0;
				}

				gWPArray[i]->flags = flags;
				gWPArray[i]->weight = 0; // Calculated elsewhere
				gWPArray[i]->associated_entity = ENTITYNUM_NONE; // Set elsewhere
				gWPArray[i]->disttonext = 0; // Calculated elsewhere
				gWPArray[i]->forceJumpTo = 0;
				gWPArray[i]->index = i;
				gWPArray[i]->inuse = 1;
				VectorCopy(origin, gWPArray[i]->origin);
				gWPNum++;
			}
			break;
		}

		i--;
	}

	return 1;
}


int CreateNewWP_InsertUnder(vec3_t origin, int flags, int afterindex)
{
	int foundindex;
	int foundanindex;
	int i;

	foundindex = 0;
	foundanindex = 0;
	i = 0;

	if (gWPNum >= MAX_WPARRAY_SIZE)
	{
		if (!g_RMG.integer)
		{
			G_Printf(S_COLOR_YELLOW "Warning: Waypoint limit hit (%i)\n", MAX_WPARRAY_SIZE);
		}
		return 0;
	}

	if (afterindex < 0 || afterindex >= gWPNum)
	{
		G_Printf(S_COLOR_YELLOW "Waypoint number %i does not exist\n", afterindex);
		return 0;
	}

	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse && gWPArray[i]->index == afterindex)
		{
			foundindex = i;
			foundanindex = 1;
			break;
		}

		i++;
	}

	if (!foundanindex)
	{
		G_Printf(S_COLOR_YELLOW "Waypoint index %i should exist, but does not (?)\n", afterindex);
		return 0;
	}

	i = gWPNum;

	while (i >= 0)
	{
		if (gWPArray[i] && gWPArray[i]->inuse && gWPArray[i]->index != foundindex)
		{
			TransferWPData(i, i+1);
		}
		else if (gWPArray[i] && gWPArray[i]->inuse && gWPArray[i]->index == foundindex)
		{
			//i++;
			TransferWPData(i, i+1);

			if (!gWPArray[i])
			{
				gWPArray[i] = (wpobject_t *)B_Alloc(sizeof(wpobject_t));
			}

			gWPArray[i]->flags = flags;
			gWPArray[i]->weight = 0; //calculated elsewhere
			gWPArray[i]->associated_entity = ENTITYNUM_NONE; //set elsewhere
			gWPArray[i]->disttonext = 0; //calculated elsewhere
			gWPArray[i]->forceJumpTo = 0;
			gWPArray[i]->index = i;
			gWPArray[i]->inuse = 1;
			VectorCopy(origin, gWPArray[i]->origin);
			gWPNum++;
			break;
		}

		i--;
	}

	return 1;
}

void TeleportToWP(gentity_t *pl, int afterindex)
{
	int foundindex;
	int foundanindex;
	int i;

	if (!pl || !pl->client)
	{
		return;
	}

	foundindex = 0;
	foundanindex = 0;
	i = 0;

	if (afterindex < 0 || afterindex >= gWPNum)
	{
		G_Printf(S_COLOR_YELLOW "Waypoint number %i does not exist\n", afterindex);
		return;
	}

	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse && gWPArray[i]->index == afterindex)
		{
			foundindex = i;
			foundanindex = 1;
			break;
		}

		i++;
	}

	if (!foundanindex)
	{
		G_Printf(S_COLOR_YELLOW "Waypoint index %i should exist, but does not (?)\n", afterindex);
		return;
	}

	VectorCopy(gWPArray[foundindex]->origin, pl->client->ps.origin);

	return;
}

void WPFlagsModify(int wpnum, int flags)
{
	if (wpnum < 0 || wpnum >= gWPNum || !gWPArray[wpnum] || !gWPArray[wpnum]->inuse)
	{
		G_Printf(S_COLOR_YELLOW "WPFlagsModify: Waypoint %i does not exist\n", wpnum);
		return;
	}

	gWPArray[wpnum]->flags = flags;
}

static int NotWithinRange(int base, int extent)
{
	if (extent > base && base+5 >= extent)
	{
		return 0;
	}

	if (extent < base && base-5 <= extent)
	{
		return 0;
	}

	return 1;
}

int NodeHere(vec3_t spot)
{
	int i;

	i = 0;

	while (i < nodenum)
	{
		if ((int)nodetable[i].origin[0] == (int)spot[0] &&
			(int)nodetable[i].origin[1] == (int)spot[1])
		{
			if ((int)nodetable[i].origin[2] == (int)spot[2] ||
				((int)nodetable[i].origin[2] < (int)spot[2] && (int)nodetable[i].origin[2]+5 > (int)spot[2]) ||
				((int)nodetable[i].origin[2] > (int)spot[2] && (int)nodetable[i].origin[2]-5 < (int)spot[2]))
			{
				return 1;
			}
		}
		i++;
	}

	return 0;
}

int CanGetToVector(vec3_t org1, vec3_t org2, vec3_t mins, vec3_t maxs)
{
	trace_t tr;

	trap_Trace(&tr, org1, mins, maxs, org2, ENTITYNUM_NONE, MASK_SOLID);

	if (tr.fraction == 1 && !tr.startsolid && !tr.allsolid)
	{
		return 1;
	}

	return 0;
}

#if 0
int CanGetToVectorTravel(vec3_t org1, vec3_t org2, vec3_t mins, vec3_t maxs)
{
	trace_t tr;
	vec3_t a, ang, fwd;
	vec3_t midpos, dmid;
	float startheight, midheight, fLen;

	mins[2] = -13;
	maxs[2] = 13;

	trap_Trace(&tr, org1, mins, maxs, org2, ENTITYNUM_NONE, MASK_SOLID);

	if (tr.fraction != 1 || tr.startsolid || tr.allsolid)
	{
		return 0;
	}

	VectorSubtract(org2, org1, a);

	vectoangles(a, ang);

	AngleVectors(ang, fwd, NULL, NULL);

	fLen = VectorLength(a)/2;

	midpos[0] = org1[0] + fwd[0]*fLen;
	midpos[1] = org1[1] + fwd[1]*fLen;
	midpos[2] = org1[2] + fwd[2]*fLen;

	VectorCopy(org1, dmid);
	dmid[2] -= 1024;

	trap_Trace(&tr, midpos, NULL, NULL, dmid, ENTITYNUM_NONE, MASK_SOLID);

	startheight = org1[2] - tr.endpos[2];

	VectorCopy(midpos, dmid);
	dmid[2] -= 1024;

	trap_Trace(&tr, midpos, NULL, NULL, dmid, ENTITYNUM_NONE, MASK_SOLID);

	if (tr.startsolid || tr.allsolid)
	{
		return 1;
	}

	midheight = midpos[2] - tr.endpos[2];

	if (midheight > startheight*2)
	{
		return 0; //too steep of a drop.. can't go on
	}

	return 1;
}
#else
int CanGetToVectorTravel(vec3_t org1, vec3_t moveTo, vec3_t mins, vec3_t maxs)
//int ExampleAnimEntMove(gentity_t *self, vec3_t moveTo, float stepSize)
{
	trace_t tr;
	vec3_t stepTo;
	vec3_t stepSub;
	vec3_t stepGoal;
	vec3_t workingOrg;
	vec3_t lastIncrement;
	vec3_t finalMeasure;
	float stepSize = 0;
	float measureLength = 0;
	int didMove = 0;
	int traceMask = MASK_PLAYERSOLID;
	qboolean initialDone = qfalse;

	VectorCopy(org1, workingOrg);
	VectorCopy(org1, lastIncrement);

	VectorCopy(moveTo, stepTo);
	stepTo[2] = workingOrg[2];

	VectorSubtract(stepTo, workingOrg, stepSub);
	stepSize = VectorLength(stepSub); //make the step size the length of the original positions without Z

	VectorNormalize(stepSub);

	while (!initialDone || didMove)
	{
		initialDone = qtrue;
		didMove = 0;

		stepGoal[0] = workingOrg[0] + stepSub[0]*stepSize;
		stepGoal[1] = workingOrg[1] + stepSub[1]*stepSize;
		stepGoal[2] = workingOrg[2] + stepSub[2]*stepSize;

		trap_Trace(&tr, workingOrg, mins, maxs, stepGoal, ENTITYNUM_NONE, traceMask);

		if (!tr.startsolid && !tr.allsolid && tr.fraction)
		{
			vec3_t vecSub;
			VectorSubtract(workingOrg, tr.endpos, vecSub);

			if (VectorLength(vecSub) > (stepSize/2))
			{
				workingOrg[0] = tr.endpos[0];
				workingOrg[1] = tr.endpos[1];
				//trap_LinkEntity(self);
				didMove = 1;
			}
		}
		
		if (didMove != 1)
		{ //stair check
			vec3_t trFrom;
			vec3_t trTo;
			vec3_t trDir;
			vec3_t vecMeasure;

			VectorCopy(tr.endpos, trFrom);
			trFrom[2] += 16;

			VectorSubtract(/*tr.endpos*/stepGoal, workingOrg, trDir);
			VectorNormalize(trDir);
			trTo[0] = tr.endpos[0] + trDir[0]*2;
			trTo[1] = tr.endpos[1] + trDir[1]*2;
			trTo[2] = tr.endpos[2] + trDir[2]*2;
			trTo[2] += 16;

			VectorSubtract(trFrom, trTo, vecMeasure);

			if (VectorLength(vecMeasure) > 1)
			{
				trap_Trace(&tr, trFrom, mins, maxs, trTo, ENTITYNUM_NONE, traceMask);

				if (!tr.startsolid && !tr.allsolid && tr.fraction == 1)
				{ //clear trace here, probably up a step
					vec3_t trDown;
					vec3_t trUp;
					VectorCopy(tr.endpos, trUp);
					VectorCopy(tr.endpos, trDown);
					trDown[2] -= 16;

					trap_Trace(&tr, trFrom, mins, maxs, trTo, ENTITYNUM_NONE, traceMask);

					if (!tr.startsolid && !tr.allsolid)
					{ //plop us down on the step after moving up
						VectorCopy(tr.endpos, workingOrg);
						//trap_LinkEntity(self);
						didMove = 1;
					}
				}
			}
		}

		VectorSubtract(lastIncrement, workingOrg, finalMeasure);
		measureLength = VectorLength(finalMeasure);

		if (!measureLength)
		{ //no progress, break out. If last movement was a sucess didMove will equal 1.
			break;
		}

		stepSize -= measureLength; //subtract the progress distance from the step size so we don't overshoot the mark.
		if (stepSize <= 0)
		{
			break;
		}

		VectorCopy(workingOrg, lastIncrement);
	}

	return didMove;
}
#endif

int ConnectTrail(int startindex, int endindex, qboolean behindTheScenes)
{
	int foundit;
	int cancontinue;
	int i;
	int failsafe;
	int successnodeindex;
	int insertindex;
	int prenodestart;
	static byte extendednodes[MAX_NODETABLE_SIZE];
	float fvecmeas;
	float baseheight;
	float branchDistance;
	float maxDistFactor = 256;
	vec3_t a;
	vec3_t startplace, starttrace;
	vec3_t mins, maxs;
	vec3_t testspot;
	vec3_t validspotpos;
	trace_t tr;
	if (g_RMG.integer)
	{ //this might be temporary. Or not.
		if (!(gWPArray[startindex]->flags & WPFLAG_NEVERONEWAY) &&
			!(gWPArray[endindex]->flags & WPFLAG_NEVERONEWAY))
		{
			gWPArray[startindex]->flags |= WPFLAG_ONEWAY_FWD;
			gWPArray[endindex]->flags |= WPFLAG_ONEWAY_BACK;
		}
		return 0;
	}

	if (!g_RMG.integer)
	{
		branchDistance = TABLE_BRANCH_DISTANCE;
	}
	else
	{
		branchDistance = 512; //be less precise here, terrain is fairly broad, and we don't want to take an hour precalculating
	}

	if (g_RMG.integer)
	{
		maxDistFactor = 700;
	}

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = 0;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 0;

	nodenum = 0;
	foundit = 0;

	i = 0;

	successnodeindex = 0;

	while (i < MAX_NODETABLE_SIZE) //clear it out before using it
	{
		nodetable[i].flags = 0;
//		nodetable[i].index = 0;
		nodetable[i].inuse = 0;
		nodetable[i].neighbornum = 0;
		nodetable[i].origin[0] = 0;
		nodetable[i].origin[1] = 0;
		nodetable[i].origin[2] = 0;
		nodetable[i].weight = 0;

		extendednodes[i] = 0;

		i++;
	}

	i = 0;

	if (!behindTheScenes)
	{
		G_Printf(S_COLOR_YELLOW "Point %i is not connected to %i - Repairing...\n", startindex, endindex);
	}

	VectorCopy(gWPArray[startindex]->origin, startplace);

	VectorCopy(startplace, starttrace);

	starttrace[2] -= 4096;

	trap_Trace(&tr, startplace, NULL, NULL, starttrace, ENTITYNUM_NONE, MASK_SOLID);

	baseheight = startplace[2] - tr.endpos[2];

	cancontinue = 1;

	VectorCopy(startplace, nodetable[nodenum].origin);
	nodetable[nodenum].weight = 1;
	nodetable[nodenum].inuse = 1;
//	nodetable[nodenum].index = nodenum;
	nodenum++;

	while (nodenum < MAX_NODETABLE_SIZE && !foundit && cancontinue)
	{
		if (g_RMG.integer)
		{ //adjust the branch distance dynamically depending on the distance from the start and end points.
			vec3_t startDist;
			vec3_t endDist;
			float startDistf;
			float endDistf;

			VectorSubtract(nodetable[nodenum-1].origin, gWPArray[startindex]->origin, startDist);
			VectorSubtract(nodetable[nodenum-1].origin, gWPArray[endindex]->origin, endDist);

			startDistf = VectorLength(startDist);
			endDistf = VectorLength(endDist);

			if (startDistf < 64 || endDistf < 64)
			{
				branchDistance = 64;
			}
			else if (startDistf < 128 || endDistf < 128)
			{
				branchDistance = 128;
			}
			else if (startDistf < 256 || endDistf < 256)
			{
				branchDistance = 256;
			}
			else if (startDistf < 512 || endDistf < 512)
			{
				branchDistance = 512;
			}
			else
			{
				branchDistance = 800;
			}
		}
		cancontinue = 0;
		i = 0;
		prenodestart = nodenum;

		while (i < prenodestart)
		{
			if (extendednodes[i] != 1)
			{
				VectorSubtract(gWPArray[endindex]->origin, nodetable[i].origin, a);
				fvecmeas = VectorLength(a);

				if (fvecmeas < 128 && CanGetToVector(gWPArray[endindex]->origin, nodetable[i].origin, mins, maxs))
				{
					foundit = 1;
					successnodeindex = i;
					break;
				}

				VectorCopy(nodetable[i].origin, testspot);
				testspot[0] += branchDistance;

				VectorCopy(testspot, starttrace);

				starttrace[2] -= 4096;

				trap_Trace(&tr, testspot, NULL, NULL, starttrace, ENTITYNUM_NONE, MASK_SOLID);

				testspot[2] = tr.endpos[2]+baseheight;

				if (!NodeHere(testspot) && !tr.startsolid && !tr.allsolid && CanGetToVector(nodetable[i].origin, testspot, mins, maxs))
				{
					VectorCopy(testspot, nodetable[nodenum].origin);
					nodetable[nodenum].inuse = 1;
//					nodetable[nodenum].index = nodenum;
					nodetable[nodenum].weight = nodetable[i].weight+1;
					nodetable[nodenum].neighbornum = i;
					if ((nodetable[i].origin[2] - nodetable[nodenum].origin[2]) > 50)
					{ //if there's a big drop, make sure we know we can't just magically fly back up
						nodetable[nodenum].flags = WPFLAG_ONEWAY_FWD;
					}
					nodenum++;
					cancontinue = 1;
				}

				if (nodenum >= MAX_NODETABLE_SIZE)
				{
					break; //failure
				}

				VectorCopy(nodetable[i].origin, testspot);
				testspot[0] -= branchDistance;

				VectorCopy(testspot, starttrace);

				starttrace[2] -= 4096;

				trap_Trace(&tr, testspot, NULL, NULL, starttrace, ENTITYNUM_NONE, MASK_SOLID);

				testspot[2] = tr.endpos[2]+baseheight;

				if (!NodeHere(testspot) && !tr.startsolid && !tr.allsolid && CanGetToVector(nodetable[i].origin, testspot, mins, maxs))
				{
					VectorCopy(testspot, nodetable[nodenum].origin);
					nodetable[nodenum].inuse = 1;
//					nodetable[nodenum].index = nodenum;
					nodetable[nodenum].weight = nodetable[i].weight+1;
					nodetable[nodenum].neighbornum = i;
					if ((nodetable[i].origin[2] - nodetable[nodenum].origin[2]) > 50)
					{ //if there's a big drop, make sure we know we can't just magically fly back up
						nodetable[nodenum].flags = WPFLAG_ONEWAY_FWD;
					}
					nodenum++;
					cancontinue = 1;
				}

				if (nodenum >= MAX_NODETABLE_SIZE)
				{
					break; //failure
				}

				VectorCopy(nodetable[i].origin, testspot);
				testspot[1] += branchDistance;

				VectorCopy(testspot, starttrace);

				starttrace[2] -= 4096;

				trap_Trace(&tr, testspot, NULL, NULL, starttrace, ENTITYNUM_NONE, MASK_SOLID);

				testspot[2] = tr.endpos[2]+baseheight;

				if (!NodeHere(testspot) && !tr.startsolid && !tr.allsolid && CanGetToVector(nodetable[i].origin, testspot, mins, maxs))
				{
					VectorCopy(testspot, nodetable[nodenum].origin);
					nodetable[nodenum].inuse = 1;
//					nodetable[nodenum].index = nodenum;
					nodetable[nodenum].weight = nodetable[i].weight+1;
					nodetable[nodenum].neighbornum = i;
					if ((nodetable[i].origin[2] - nodetable[nodenum].origin[2]) > 50)
					{ //if there's a big drop, make sure we know we can't just magically fly back up
						nodetable[nodenum].flags = WPFLAG_ONEWAY_FWD;
					}
					nodenum++;
					cancontinue = 1;
				}

				if (nodenum >= MAX_NODETABLE_SIZE)
				{
					break; //failure
				}

				VectorCopy(nodetable[i].origin, testspot);
				testspot[1] -= branchDistance;

				VectorCopy(testspot, starttrace);

				starttrace[2] -= 4096;

				trap_Trace(&tr, testspot, NULL, NULL, starttrace, ENTITYNUM_NONE, MASK_SOLID);

				testspot[2] = tr.endpos[2]+baseheight;

				if (!NodeHere(testspot) && !tr.startsolid && !tr.allsolid && CanGetToVector(nodetable[i].origin, testspot, mins, maxs))
				{
					VectorCopy(testspot, nodetable[nodenum].origin);
					nodetable[nodenum].inuse = 1;
//					nodetable[nodenum].index = nodenum;
					nodetable[nodenum].weight = nodetable[i].weight+1;
					nodetable[nodenum].neighbornum = i;
					if ((nodetable[i].origin[2] - nodetable[nodenum].origin[2]) > 50)
					{ //if there's a big drop, make sure we know we can't just magically fly back up
						nodetable[nodenum].flags = WPFLAG_ONEWAY_FWD;
					}
					nodenum++;
					cancontinue = 1;
				}

				if (nodenum >= MAX_NODETABLE_SIZE)
				{
					break; //failure
				}

				extendednodes[i] = 1;
			}

			i++;
		}
	}

	if (!foundit)
	{
#ifndef _DEBUG //if debug just always print this.
		if (!behindTheScenes)
#endif
		{
			G_Printf(S_COLOR_RED "Could not link %i to %i, unreachable by node branching.\n", startindex, endindex);
		}
		gWPArray[startindex]->flags |= WPFLAG_ONEWAY_FWD;
		gWPArray[endindex]->flags |= WPFLAG_ONEWAY_BACK;
		if (!behindTheScenes)
		{
			G_Printf(S_COLOR_YELLOW "Since points cannot be connected, point %i has been flagged as only-forward and point %i has been flagged as only-backward.\n", startindex, endindex);
		}

		/*while (nodenum >= 0)
		{
			if (nodetable[nodenum].origin[0] || nodetable[nodenum].origin[1] || nodetable[nodenum].origin[2])
			{
				CreateNewWP(nodetable[nodenum].origin, nodetable[nodenum].flags);
			}

			nodenum--;
		}*/
		//The above code transfers nodes into the "rendered" waypoint array. Strictly for debugging.

		if (!behindTheScenes)
		{ //just use what we have if we're auto-pathing the level
			return 0;
		}
		else
		{
			vec3_t endDist;
			int nCount = 0;
			int idealNode = -1;
			float bestDist = 0;
			float testDist;

			if (nodenum <= 10)
			{ //not enough to even really bother.
				return 0;
			}

			//Since it failed, find whichever node is closest to the desired end.
			while (nCount < nodenum)
			{
				VectorSubtract(nodetable[nCount].origin, gWPArray[endindex]->origin, endDist);
				testDist = VectorLength(endDist);
				if (idealNode == -1)
				{
					idealNode = nCount;
					bestDist = testDist;
					nCount++;
					continue;
				}

				if (testDist < bestDist)
				{
					idealNode = nCount;
					bestDist = testDist;
				}

				nCount++;
			}

			if (idealNode == -1)
			{
				return 0;
			}

			successnodeindex = idealNode;
		}
	}

	i = successnodeindex;
	insertindex = startindex;
	failsafe = 0;
	VectorCopy(gWPArray[startindex]->origin, validspotpos);

	while (failsafe < MAX_NODETABLE_SIZE && i < MAX_NODETABLE_SIZE && i >= 0)
	{
		VectorSubtract(validspotpos, nodetable[i].origin, a);
		if (!nodetable[nodetable[i].neighbornum].inuse || !CanGetToVectorTravel(validspotpos, /*nodetable[nodetable[i].neighbornum].origin*/nodetable[i].origin, mins, maxs) || VectorLength(a) > maxDistFactor || (!CanGetToVectorTravel(validspotpos, gWPArray[endindex]->origin, mins, maxs) && CanGetToVectorTravel(nodetable[i].origin, gWPArray[endindex]->origin, mins, maxs)) )
		{
			nodetable[i].flags |= WPFLAG_CALCULATED;
			if (!CreateNewWP_InTrail(nodetable[i].origin, nodetable[i].flags, insertindex))
			{
				if (!behindTheScenes)
				{
					G_Printf(S_COLOR_RED "Could not link %i to %i, waypoint limit hit.\n", startindex, endindex);
				}
				return 0;
			}

			VectorCopy(nodetable[i].origin, validspotpos);
		}

		if (i == 0)
		{
			break;
		}

		i = nodetable[i].neighbornum;

		failsafe++;
	}

	if (!behindTheScenes)
	{
		G_Printf(S_COLOR_YELLOW "Finished connecting %i to %i.\n", startindex, endindex);
	}

	return 1;
}

int OpposingEnds(int start, int end)
{
	if (!gWPArray[start] || !gWPArray[start]->inuse || !gWPArray[end] || !gWPArray[end]->inuse)
	{
		return 0;
	}

	if ((gWPArray[start]->flags & WPFLAG_ONEWAY_FWD) &&
		(gWPArray[end]->flags & WPFLAG_ONEWAY_BACK))
	{
		return 1;
	}

	return 0;
}

int DoorBlockingSection(int start, int end)
{ //if a door blocks the trail, we'll just have to assume the points on each side are in visibility when it's open
	trace_t tr;
	gentity_t *testdoor;
	int start_trace_index;

	if (!gWPArray[start] || !gWPArray[start]->inuse || !gWPArray[end] || !gWPArray[end]->inuse)
	{
		return 0;
	}

	trap_Trace(&tr, gWPArray[start]->origin, NULL, NULL, gWPArray[end]->origin, ENTITYNUM_NONE, MASK_SOLID);

	if (tr.fraction == 1)
	{
		return 0;
	}

	testdoor = &g_entities[tr.entityNum];

	if (!testdoor)
	{
		return 0;
	}

	if (!strstr(testdoor->classname, "func_"))
	{
		return 0;
	}

	start_trace_index = tr.entityNum;

	trap_Trace(&tr, gWPArray[end]->origin, NULL, NULL, gWPArray[start]->origin, ENTITYNUM_NONE, MASK_SOLID);

	if (tr.fraction == 1)
	{
		return 0;
	}

	if (start_trace_index == tr.entityNum)
	{
		return 1;
	}

	return 0;
}

int RepairPaths(qboolean behindTheScenes)
{
	int i;
	int preAmount = 0;
	int ctRet;
	vec3_t a;
	float maxDistFactor = 400;

	if (!gWPNum)
	{
		return 0;
	}

	if (g_RMG.integer)
	{
		maxDistFactor = 800; //higher tolerance here.
	}

	i = 0;

	preAmount = gWPNum;

	trap_Cvar_Update(&bot_wp_distconnect);
	trap_Cvar_Update(&bot_wp_visconnect);

	// We access i+1 below, so stop at gWPNum-1 to avoid reading past the end.
	while (i + 1 < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse && gWPArray[i+1] && gWPArray[i+1]->inuse)
		{
			VectorSubtract(gWPArray[i]->origin, gWPArray[i+1]->origin, a);

			if (!(gWPArray[i+1]->flags & WPFLAG_NOVIS) &&
				!(gWPArray[i+1]->flags & WPFLAG_JUMP) && //don't calculate on jump points because they might not always want to be visible (in cases of force jumping)
				!(gWPArray[i]->flags & WPFLAG_CALCULATED) && //don't calculate it again
				!OpposingEnds(i, i+1) &&
				((bot_wp_distconnect.value && VectorLength(a) > maxDistFactor) || (!OrgVisible(gWPArray[i]->origin, gWPArray[i+1]->origin, ENTITYNUM_NONE) && bot_wp_visconnect.value) ) &&
				!DoorBlockingSection(i, i+1))
			{
				ctRet = ConnectTrail(i, i+1, behindTheScenes);

				if (gWPNum >= MAX_WPARRAY_SIZE)
				{ //Bad!
					gWPNum = MAX_WPARRAY_SIZE;
					break;
				}

				/*if (!ctRet)
				{
					return 0;
				}*/ //we still want to write it..
			}
		}

		i++;
	}

	return 1;
}

int OrgVisibleCurve(vec3_t org1, vec3_t mins, vec3_t maxs, vec3_t org2, int ignore)
{
	trace_t tr;
	vec3_t evenorg1;

	VectorCopy(org1, evenorg1);
	evenorg1[2] = org2[2];

	trap_Trace(&tr, evenorg1, mins, maxs, org2, ignore, MASK_SOLID);

	if (tr.fraction == 1 && !tr.startsolid && !tr.allsolid)
	{
		trap_Trace(&tr, evenorg1, mins, maxs, org1, ignore, MASK_SOLID);

		if (tr.fraction == 1 && !tr.startsolid && !tr.allsolid)
		{
			return 1;
		}
	}

	return 0;
}

int CanForceJumpTo(int baseindex, int testingindex, float distance)
{
	float heightdif;
	vec3_t xy_base, xy_test, v, mins, maxs;
	wpobject_t *wpBase = gWPArray[baseindex];
	wpobject_t *wpTest = gWPArray[testingindex];

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = -15; //-1
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 15; //1

	if (!wpBase || !wpBase->inuse || !wpTest || !wpTest->inuse)
	{
		return 0;
	}

	if (distance > 400)
	{
		return 0;
	}

	VectorCopy(wpBase->origin, xy_base);
	VectorCopy(wpTest->origin, xy_test);

	xy_base[2] = xy_test[2];

	VectorSubtract(xy_base, xy_test, v);

	if (VectorLength(v) > MAX_NEIGHBOR_LINK_DISTANCE)
	{
		return 0;
	}

	if ((int)wpBase->origin[2] < (int)wpTest->origin[2])
	{
		heightdif = wpTest->origin[2] - wpBase->origin[2];
	}
	else
	{
		return 0; //err..
	}

	if (heightdif < 128)
	{ //don't bother..
		return 0;
	}

	if (heightdif > 512)
	{ //too high
		return 0;
	}

	if (!OrgVisibleCurve(wpBase->origin, mins, maxs, wpTest->origin, ENTITYNUM_NONE))
	{
		return 0;
	}

	if (heightdif > 400)
	{
		return 3;
	}
	else if (heightdif > 256)
	{
		return 2;
	}
	else
	{
		return 1;
	}
}

void CalculatePaths(void)
{
	int i;
	int c;
	int forceJumpable;
	int maxNeighborDist = MAX_NEIGHBOR_LINK_DISTANCE;
	float nLDist;
	vec3_t a;
	vec3_t mins, maxs;

	if (!gWPNum)
	{
		return;
	}

	if (g_RMG.integer)
	{
		maxNeighborDist = DEFAULT_GRID_SPACING + (DEFAULT_GRID_SPACING*0.5);
	}

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = -15; //-1
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 15; //1

	//now clear out all the neighbor data before we recalculate
	i = 0;

	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse && gWPArray[i]->neighbornum)
		{
			memset(gWPArray[i]->neighbors, 0, sizeof(gWPArray[i]->neighbors));
			gWPArray[i]->neighbornum = 0;
		}

		i++;
	}

	i = 0;

	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse)
		{
			c = 0;

			while (c < gWPNum)
			{
				if (gWPArray[c] && gWPArray[c]->inuse && i != c &&
					NotWithinRange(i, c))
				{
					VectorSubtract(gWPArray[i]->origin, gWPArray[c]->origin, a);

					nLDist = VectorLength(a);
					//[BotTweaks]
					//I'm removing this part of the neighbor detection code since it's allowing neighbors 
					//between waypoints that can't see each other.
					forceJumpable = 0;
					//forceJumpable = CanForceJumpTo(i, c, nLDist);
					//[/BotTweaks]

					// Allow small Z differences (ramps/steps) so bots don't get "blocked" by strict height matching.
					// Keep conservative tolerances to avoid creating nonsense neighbors.
					{
						float zTol = (g_RMG.integer) ? 96.0f : 64.0f;
						float zDiff = gWPArray[i]->origin[2] - gWPArray[c]->origin[2];
						if (zDiff < 0.0f) { zDiff = -zDiff; }
						// Reuse zDiff/zTol just below in the neighbor tests.
						// (scoped block keeps the variables tight)
						
						if ((nLDist < maxNeighborDist || forceJumpable) &&
							(zDiff <= zTol || forceJumpable) &&
							(OrgVisibleBox(gWPArray[i]->origin, mins, maxs, gWPArray[c]->origin, ENTITYNUM_NONE) || forceJumpable))
						{
							gWPArray[i]->neighbors[gWPArray[i]->neighbornum].num = c;
							if (forceJumpable && ((int)gWPArray[i]->origin[2] != (int)gWPArray[c]->origin[2] || nLDist < maxNeighborDist))
							{
								gWPArray[i]->neighbors[gWPArray[i]->neighbornum].forceJumpTo = forceJumpable;
							}
							else
							{
								gWPArray[i]->neighbors[gWPArray[i]->neighbornum].forceJumpTo = 0;
							}
							gWPArray[i]->neighbornum++;
						}
					}

					if (gWPArray[i]->neighbornum >= MAX_NEIGHBOR_SIZE)
					{
						break;
					}
				}
				c++;
			}
		}
		i++;
	}
}

gentity_t *GetObjectThatTargets(gentity_t *ent)
{
	gentity_t *next = NULL;

	if (!ent->targetname)
	{
		return NULL;
	}

	next = G_Find( next, FOFS(target), ent->targetname );

	if (next)
	{
		return next;
	}

	return NULL;
}

void CalculateSiegeGoals(void)
{
	int i = 0;
	int looptracker = 0;
	int wpindex = 0;
	vec3_t dif;
	gentity_t *ent;
	gentity_t *tent = NULL, *t2ent = NULL;

	while (i < level.num_entities)
	{
		ent = &g_entities[i];

		tent = NULL;

		if (ent && ent->classname && strcmp(ent->classname, "info_siege_objective") == 0)
		{
			tent = ent;
			t2ent = GetObjectThatTargets(tent);
			looptracker = 0;

			while (t2ent && looptracker < 2048)
			{ //looptracker keeps us from getting stuck in case something is set up weird on this map
				tent = t2ent;
				t2ent = GetObjectThatTargets(tent);
				looptracker++;
			}

			if (looptracker >= 2048)
			{ //something unpleasent has happened
				tent = NULL;
				break;
			}
		}

		if (tent && ent && tent != ent)
		{ //tent should now be the object attached to the mission objective
			dif[0] = (tent->r.absmax[0]+tent->r.absmin[0])/2;
			dif[1] = (tent->r.absmax[1]+tent->r.absmin[1])/2;
			dif[2] = (tent->r.absmax[2]+tent->r.absmin[2])/2;

			wpindex = GetNearestVisibleWP(dif, tent->s.number);

			if (wpindex != -1 && gWPArray[wpindex] && gWPArray[wpindex]->inuse)
			{ //found the waypoint nearest the center of this objective-related object
				if (ent->side == SIEGETEAM_TEAM1)
				{
					gWPArray[wpindex]->flags |= WPFLAG_SIEGE_IMPERIALOBJ;
				}
				else
				{
					gWPArray[wpindex]->flags |= WPFLAG_SIEGE_REBELOBJ;
				}

				gWPArray[wpindex]->associated_entity = tent->s.number;
			}
		}

		i++;
	}
}


//[NewWeapons][EnhancedImpliment]
//float botGlobalNavWeaponWeights[MAX_PLAYER_WEAPONS/*WP_NUM_WEAPONS*/] =
float botGlobalNavWeaponWeights[WP_NUM_WEAPONS] =
//[/NewWeapons][EnhancedImpliment]
{
	0,//WP_NONE,

	0,//WP_STUN_BATON,
	0,//WP_MELEE
	0,//WP_SABER,				 // NOTE: lots of code assumes this is the first weapon (... which is crap) so be careful -Ste.
	0,//WP_BRYAR_PISTOL,
	3,//WP_BLASTER,
	5,//WP_DISRUPTOR,
	4,//WP_BOWCASTER,
	6,//WP_REPEATER,
	7,//WP_DEMP2,
	8,//WP_FLECHETTE,
	9,//WP_CONCUSSION,
	9,//WP_ROCKET_LAUNCHER,
	3,//WP_THERMAL,
	3,//WP_TRIP_MINE,
	//[NewWeapons][EnhancedImpliment]
	/*
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	3,//WP_DET_PACK,
	*/
	//[/NewWeapons][EnhancedImpliment]

	3,//WP_DET_PACK,
	0,//WP_BRYAR_OLD,			  
	0//WP_EMPLACED_GUN,
};

int GetNearestVisibleWPToItem(vec3_t org, int ignore)
{
	int i;
	float bestdist;
	float flLen;
	int bestindex;
	vec3_t a, mins, maxs;

	i = 0;
	bestdist = 64; //has to be less than 64 units to the item or it isn't safe enough
	bestindex = -1;

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = 0;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 0;

	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse &&
			gWPArray[i]->origin[2]-15 < org[2] &&
			gWPArray[i]->origin[2]+15 > org[2])
		{
			VectorSubtract(org, gWPArray[i]->origin, a);
			flLen = VectorLength(a);

			if (flLen < bestdist && trap_InPVS(org, gWPArray[i]->origin) && OrgVisibleBox(org, mins, maxs, gWPArray[i]->origin, ignore))
			{
				bestdist = flLen;
				bestindex = i;
			}
		}

		i++;
	}

	return bestindex;
}

void CalculateWeightGoals(void)
{ //set waypoint weights depending on weapon and item placement
	int i = 0;
	int wpindex = 0;
	gentity_t *ent;
	float weight;

	trap_Cvar_Update(&bot_wp_clearweight);

	if (bot_wp_clearweight.integer)
	{ //if set then flush out all weight/goal values before calculating them again
		while (i < gWPNum)
		{
			if (gWPArray[i] && gWPArray[i]->inuse)
			{
				gWPArray[i]->weight = 0;

				if (gWPArray[i]->flags & WPFLAG_GOALPOINT)
				{
					gWPArray[i]->flags -= WPFLAG_GOALPOINT;
				}
			}

			i++;
		}
	}

	i = 0;

	while (i < level.num_entities)
	{
		ent = &g_entities[i];

		weight = 0;

		if (ent && ent->classname)
		{
			if (strcmp(ent->classname, "item_seeker") == 0)
			{
				weight = 2;
			}
			else if (strcmp(ent->classname, "item_shield") == 0)
			{
				weight = 2;
			}
			else if (strcmp(ent->classname, "item_medpac") == 0)
			{
				weight = 2;
			}
			else if (strcmp(ent->classname, "item_sentry_gun") == 0)
			{
				weight = 2;
			}
			else if (strcmp(ent->classname, "item_force_enlighten_dark") == 0)
			{
				weight = 5;
			}
			else if (strcmp(ent->classname, "item_force_enlighten_light") == 0)
			{
				weight = 5;
			}
			else if (strcmp(ent->classname, "item_force_boon") == 0)
			{
				weight = 5;
			}
			else if (strcmp(ent->classname, "item_ysalimari") == 0)
			{
				weight = 2;
			}
			else if (strstr(ent->classname, "weapon_") && ent->item)
			{
				weight = botGlobalNavWeaponWeights[ent->item->giTag];
			}
			else if (ent->item && ent->item->giType == IT_AMMO)
			{
				weight = 3;
			}
		}

		if (ent && weight)
		{
			wpindex = GetNearestVisibleWPToItem(ent->s.pos.trBase, ent->s.number);

			if (wpindex != -1 && gWPArray[wpindex] && gWPArray[wpindex]->inuse)
			{ //found the waypoint nearest the center of this object
				gWPArray[wpindex]->weight = weight;
				gWPArray[wpindex]->flags |= WPFLAG_GOALPOINT;
				gWPArray[wpindex]->associated_entity = ent->s.number;
			}
		}

		i++;
	}
}

void CalculateJumpRoutes(void)
{
	int i = 0;
	float nheightdif = 0;
	float pheightdif = 0;

	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse)
		{
			if (gWPArray[i]->flags & WPFLAG_JUMP)
			{
				nheightdif = 0;
				pheightdif = 0;

				gWPArray[i]->forceJumpTo = 0;

				// Ensure you do not go out of bounds when accessing i-1 or i+1
				if (i > 0 && gWPArray[i - 1] && gWPArray[i - 1]->inuse && (gWPArray[i - 1]->origin[2] + 16) < gWPArray[i]->origin[2])
				{
					nheightdif = (gWPArray[i]->origin[2] - gWPArray[i - 1]->origin[2]);
				}

				if (i < gWPNum - 1 && gWPArray[i + 1] && gWPArray[i + 1]->inuse && (gWPArray[i + 1]->origin[2] + 16) < gWPArray[i]->origin[2])
				{
					pheightdif = (gWPArray[i]->origin[2] - gWPArray[i + 1]->origin[2]);
				}

				if (nheightdif > pheightdif)
				{
					pheightdif = nheightdif;
				}

				if (pheightdif)
				{
					if (pheightdif > 500)
					{
						gWPArray[i]->forceJumpTo = 3;
					}
					else if (pheightdif > 256)
					{
						gWPArray[i]->forceJumpTo = 2;
					}
					else if (pheightdif > 128)
					{
						gWPArray[i]->forceJumpTo = 1;
					}
				}
			}
		}

		i++;
	}
}


//[DynamicMemoryTweaks]
//setting a definition for this to simplify things
#define WPARRAY_BUFFER_SIZE 524288
//[/DynamicMemoryTweaks]
#include <float.h>
#include <limits.h>
#include <errno.h>

static void SkipRouteSpace(char **p)
{
	while (**p == ' ' || **p == '\t' || **p == '\r' || **p == '\n')
		++*p;
}

static qboolean RouteChar(char **p, char c)
{
	SkipRouteSpace(p);
	if (**p != c)
		return qfalse;
	++*p;
	return qtrue;
}

static qboolean RouteInt(char **p, int *out)
{
	char *end;
	errno = 0;
	long value = strtol(*p, &end, 10);
	if (end == *p || errno == ERANGE || value < INT_MIN || value > INT_MAX)
		return qfalse;
	*p = end;
	*out = (int)value;
	return qtrue;
}

static qboolean RouteFloat(char **p, float *out)
{
	char *end;
	double value = strtod(*p, &end);
	if (end == *p || !(value >= -FLT_MAX && value <= FLT_MAX))
		return qfalse;
	*p = end;
	*out = (float)value;
	return qtrue;
}

static qboolean ReadRoutePoint(char **p, wpobject_t *wp, int limit)
{
	memset(wp, 0, sizeof(*wp));
	wp->associated_entity = ENTITYNUM_NONE;
	if (!RouteInt(p, &wp->index) || !RouteInt(p, &wp->flags) ||
		!RouteFloat(p, &wp->weight) || !RouteChar(p, '(') ||
		!RouteFloat(p, &wp->origin[0]) || !RouteFloat(p, &wp->origin[1]) ||
		!RouteFloat(p, &wp->origin[2]) || !RouteChar(p, ')') || !RouteChar(p, '{'))
		return qfalse;
	while (!RouteChar(p, '}')) {
		if (wp->neighbornum == MAX_NEIGHBOR_SIZE)
			return qfalse;
		wpneighbor_t *link = &wp->neighbors[wp->neighbornum++];
		if (!RouteInt(p, &link->num) || link->num < 0 || link->num >= limit)
			return qfalse;
		if (**p == '-') {
			++*p;
			if (!RouteInt(p, &link->forceJumpTo) || link->forceJumpTo < 0 ||
				(link->forceJumpTo > 3 && link->forceJumpTo != 999))
				return qfalse;
		}
	}
	return RouteFloat(p, &wp->disttonext) && wp->disttonext >= 0;
}

int LoadPathData(const char *filename)
{
	fileHandle_t file;
	char path[MAX_QPATH];
	Com_sprintf(path, sizeof(path), "botroutes/%s.wnt", filename);
	int len = trap_FS_FOpenFile(path, &file, FS_READ);
	if (!file) {
		G_Printf(S_COLOR_YELLOW "Bot route data not found for %s\n", filename);
		return 2;
	}
	if (len <= 0 || len >= WPARRAY_BUFFER_SIZE) {
		trap_FS_FCloseFile(file);
		G_Printf(S_COLOR_RED "Invalid route file size in %s\n", path);
		return 0;
	}
	char *buffer = BG_TempAlloc(len + 1);
	if (!buffer) {
		trap_FS_FCloseFile(file);
		return 0;
	}
	trap_FS_Read(buffer, len, file);
	trap_FS_FCloseFile(file);
	buffer[len] = 0;
	char *p = buffer;
	int flags = 0, count = 0, maxLink = -1;
	char *points;
	wpobject_t wp;
	SkipRouteSpace(&p);
	if (*p == 'l') {
		while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') ++p;
		if (!RouteInt(&p, &flags)) goto malformed;
	}
	points = p;
	// Validate the complete graph before publishing a waypoint or a team flag.
	for (;;) {
		SkipRouteSpace(&p);
		if (p == buffer + len) break;
		if (count >= MAX_WPARRAY_SIZE || !ReadRoutePoint(&p, &wp, MAX_WPARRAY_SIZE))
			goto malformed;
		for (int i = 0; i < wp.neighbornum; ++i)
			if (wp.neighbors[i].num > maxLink) maxLink = wp.neighbors[i].num;
		++count;
	}
	if (maxLink >= count || gWPNum != 0) goto malformed;
	gLevelFlags = flags;
	p = points;
	for (int i = 0; i < count; ++i) {
		ReadRoutePoint(&p, &wp, count);
		CreateNewWP_FromObject(&wp);
		if (gWPNum != i + 1) {
			flagRed = oFlagRed = flagBlue = oFlagBlue = NULL;
			BotWaypoint_ResetMapState();
			goto malformed;
		}
	}
	BG_TempFree(len + 1);
	if (g_gametype.integer == GT_SIEGE)
		CalculateSiegeGoals();
	CalculateWeightGoals();
	CalculateJumpRoutes();
	return 1;

malformed:
	G_Printf(S_COLOR_RED "Invalid bot route %s near waypoint %d\n", path, count);
	BG_TempFree(len + 1);
	return 0;
}




void FlagObjects(void)
{
	int i = 0, bestindex = 0, found = 0;
	float bestdist = 999999, tlen = 0;
	gentity_t *flag_red, *flag_blue, *ent;
	vec3_t a, mins, maxs;
	trace_t tr;

	flag_red = NULL;
	flag_blue = NULL;

	mins[0] = -15;
	mins[1] = -15;
	mins[2] = -5;
	maxs[0] = 15;
	maxs[1] = 15;
	maxs[2] = 5;

	while (i < level.num_entities)
	{
		ent = &g_entities[i];

		if (ent && ent->inuse && ent->classname)
		{
			if (!flag_red && strcmp(ent->classname, "team_CTF_redflag") == 0)
			{
				flag_red = ent;
			}
			else if (!flag_blue && strcmp(ent->classname, "team_CTF_blueflag") == 0)
			{
				flag_blue = ent;
			}

			if (flag_red && flag_blue)
			{
				break;
			}
		}

		i++;
	}

	i = 0;

	if (!flag_red || !flag_blue)
	{
		return;
	}

	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse)
		{
			VectorSubtract(flag_red->s.pos.trBase, gWPArray[i]->origin, a);
			tlen = VectorLength(a);

			if (tlen < bestdist)
			{
				trap_Trace(&tr, flag_red->s.pos.trBase, mins, maxs, gWPArray[i]->origin, flag_red->s.number, MASK_SOLID);

				if (tr.fraction == 1 || tr.entityNum == flag_red->s.number)
				{
					bestdist = tlen;
					bestindex = i;
					found = 1;
				}
			}

		}

		i++;
	}

	if (found)
	{
		gWPArray[bestindex]->flags |= WPFLAG_RED_FLAG;
		flagRed = gWPArray[bestindex];
		oFlagRed = flagRed;
		eFlagRed = flag_red;
	}

	bestdist = 999999;
	bestindex = 0;
	found = 0;
	i = 0;

	while (i < gWPNum)
	{
		if (gWPArray[i] && gWPArray[i]->inuse)
		{
			VectorSubtract(flag_blue->s.pos.trBase, gWPArray[i]->origin, a);
			tlen = VectorLength(a);

			if (tlen < bestdist)
			{
				trap_Trace(&tr, flag_blue->s.pos.trBase, mins, maxs, gWPArray[i]->origin, flag_blue->s.number, MASK_SOLID);

				if (tr.fraction == 1 || tr.entityNum == flag_blue->s.number)
				{
					bestdist = tlen;
					bestindex = i;
					found = 1;
				}
			}

		}

		i++;
	}

	if (found)
	{
		gWPArray[bestindex]->flags |= WPFLAG_BLUE_FLAG;
		flagBlue = gWPArray[bestindex];
		oFlagBlue = flagBlue;
		eFlagBlue = flag_blue;
	}
}

int SavePathData(const char* filename)
{
    fileHandle_t f;
    char* fileString = (char*)BG_TempAlloc(WPARRAY_BUFFER_SIZE);  // Replaced BG_Alloc with BG_TempAlloc
    if (!fileString) {
        G_Printf(S_COLOR_RED "ERROR: Unable to allocate memory for fileString\n");
        return 0;
    }

    char* storeString;
    char* routePath;
    vec3_t a;
    float flLen;
    int i, s, n;

    i = 0;
    s = 0;

    if (!gWPNum)
    {
        BG_TempFree(WPARRAY_BUFFER_SIZE);  // Replaced memset with BG_TempFree
        return 0;
    }

    routePath = va("botroutes/%s.wnt", filename);
    trap_FS_FOpenFile(routePath, &f, FS_WRITE);

    if (!f)
    {
        G_Printf(S_COLOR_RED "ERROR: Could not open file to write path data\n");
        BG_TempFree(WPARRAY_BUFFER_SIZE);  // Replaced memset with BG_TempFree
        return 0;
    }

    if (!RepairPaths(qfalse)) // Check if we can see all waypoints from the last. If not, try to branch over.
    {
        trap_FS_FCloseFile(f);
        BG_TempFree(WPARRAY_BUFFER_SIZE);  // Replaced memset with BG_TempFree
        return 0;
    }

    CalculatePaths(); // Make everything nice and connected before saving
    FlagObjects(); // Flagging waypoints nearest CTF flags

    storeString = (char*)BG_TempAlloc(4096);  // Replaced B_TempAlloc with BG_TempAlloc

    // Initialize fileString to empty string
    fileString[0] = '\0';

    while (i < gWPNum)
    {
        // Ensure gWPArray[i] is valid
        if (!gWPArray[i]) {
            i++;
            continue;
        }

        Com_sprintf(storeString, 4096, "%i %i %f (%f %f %f) { ",
            gWPArray[i]->index, gWPArray[i]->flags,
            gWPArray[i]->weight, gWPArray[i]->origin[0],
            gWPArray[i]->origin[1], gWPArray[i]->origin[2]);

        n = 0;

        while (n < gWPArray[i]->neighbornum)
        {
            if (gWPArray[i]->neighbors[n].forceJumpTo)
            {
                Com_sprintf(storeString, 4096, "%s%i-%i ",
                    storeString, gWPArray[i]->neighbors[n].num,
                    gWPArray[i]->neighbors[n].forceJumpTo);
            }
            else
            {
                Com_sprintf(storeString, 4096, "%s%i ",
                    storeString, gWPArray[i]->neighbors[n].num);
            }
            n++;
        }

        if (i < gWPNum - 1 && gWPArray[i + 1] && gWPArray[i + 1]->inuse)
        {
            VectorSubtract(gWPArray[i]->origin, gWPArray[i + 1]->origin, a);
            flLen = VectorLength(a);
        }
        else
        {
            flLen = 0;
        }

        gWPArray[i]->disttonext = flLen;

        Com_sprintf(storeString, 4096, "%s} %f\n", storeString, flLen);

        Q_strcat(fileString, WPARRAY_BUFFER_SIZE, storeString);

        i++;
    }

    G_Printf("Saving data to waypoint file..\n");

    trap_FS_Write(fileString, strlen(fileString), f);

    BG_TempFree(4096);  // Replaced B_TempFree with BG_TempFree (for storeString)
    trap_FS_FCloseFile(f);
    
    BG_TempFree(WPARRAY_BUFFER_SIZE);  // Replaced memset with BG_TempFree

    trap_SendServerCommand(bot_wp_editornumber.integer, va("print \"%sPath data has been saved and updated. You may need to restart the level for some things to be properly calculated.\n", S_COLOR_YELLOW));

    return 1;
}




//#define PAINFULLY_DEBUGGING_THROUGH_VM

// Each live entity can contribute at most one spawn point or flag.
#define MAX_SPAWNPOINT_ARRAY MAX_GENTITIES
int gSpawnPointNum = 0;
gentity_t *gSpawnPoints[MAX_SPAWNPOINT_ARRAY];

int G_NearestNodeToPoint(vec3_t point)
{ //gets the node on the entire grid which is nearest to the specified coordinates.
	vec3_t vSub;
	int bestIndex = -1;
	int i = 0;
	float bestDist = 0;
	float testDist = 0;

	while (i < nodenum)
	{
		VectorSubtract(nodetable[i].origin, point, vSub);
		testDist = VectorLength(vSub);

		if (bestIndex == -1)
		{
			bestIndex = i;
			bestDist = testDist;

			i++;
			continue;
		}

		if (testDist < bestDist)
		{
			bestIndex = i;
			bestDist = testDist;
		}
		i++;
	}

	return bestIndex;
}

void G_NodeClearForNext(void)
{ //reset nodes for the next trail connection.
	int i = 0;

	while (i < nodenum)
	{
		nodetable[i].flags = 0;
		nodetable[i].weight = 99999;

		i++;
	}
}

void G_NodeClearFlags(void)
{ //only clear out flags so nodes can be reused.
	int i = 0;

	while (i < nodenum)
	{
		nodetable[i].flags = 0;

		i++;
	}
}

int G_NodeMatchingXY(float x, float y)
{ //just get the first unflagged node with the matching x,y coordinates.
	int i = 0;

	while (i < nodenum)
	{
		if (nodetable[i].origin[0] == x &&
			nodetable[i].origin[1] == y &&
			!nodetable[i].flags)
		{
			return i;
		}

		i++;
	}

	return -1;
}

int G_NodeMatchingXY_BA(int x, int y, int final)
{ //return the node with the lowest weight that matches the specified x,y coordinates.
	int i = 0;
	int bestindex = -1;
	float bestWeight = 9999;

	while (i < nodenum)
	{
		if ((int)nodetable[i].origin[0] == x &&
			(int)nodetable[i].origin[1] == y &&
			!nodetable[i].flags &&
			((nodetable[i].weight < bestWeight) || (i == final)))
		{
			if (i == final)
			{
				return i;
			}
			bestindex = i;
			bestWeight = nodetable[i].weight;
		}

		i++;
	}

	return bestindex;
}

int G_RecursiveConnection(int start, int end, int weight, qboolean traceCheck, float baseHeight)
{
	int indexDirections[4]; //0 == down, 1 == up, 2 == left, 3 == right
	int recursiveIndex = -1;
	int i = 0;
	int passWeight = weight;
	vec2_t givenXY;
	trace_t tr;

	passWeight++;
	nodetable[start].weight = passWeight;

	givenXY[0] = nodetable[start].origin[0];
	givenXY[1] = nodetable[start].origin[1];
	givenXY[0] -= DEFAULT_GRID_SPACING;
	indexDirections[0] = G_NodeMatchingXY(givenXY[0], givenXY[1]);

	givenXY[0] = nodetable[start].origin[0];
	givenXY[1] = nodetable[start].origin[1];
	givenXY[0] += DEFAULT_GRID_SPACING;
	indexDirections[1] = G_NodeMatchingXY(givenXY[0], givenXY[1]);

	givenXY[0] = nodetable[start].origin[0];
	givenXY[1] = nodetable[start].origin[1];
	givenXY[1] -= DEFAULT_GRID_SPACING;
	indexDirections[2] = G_NodeMatchingXY(givenXY[0], givenXY[1]);

	givenXY[0] = nodetable[start].origin[0];
	givenXY[1] = nodetable[start].origin[1];
	givenXY[1] += DEFAULT_GRID_SPACING;
	indexDirections[3] = G_NodeMatchingXY(givenXY[0], givenXY[1]);

	i = 0;
	while (i < 4)
	{
		if (indexDirections[i] == end)
		{ //we've connected all the way to the destination.
			return indexDirections[i];
		}

		if (indexDirections[i] != -1 && nodetable[indexDirections[i]].flags)
		{ //this point is already used, so it's not valid.
			indexDirections[i] = -1;
		}
		else if (indexDirections[i] != -1)
		{ //otherwise mark it as used.
			nodetable[indexDirections[i]].flags = 1;
		}

		if (indexDirections[i] != -1 && traceCheck)
		{ //if we care about trace visibility between nodes, perform the check and mark as not valid if the trace isn't clear.
			trap_Trace(&tr, nodetable[start].origin, NULL, NULL, nodetable[indexDirections[i]].origin, ENTITYNUM_NONE, CONTENTS_SOLID);

			if (tr.fraction != 1)
			{
				indexDirections[i] = -1;
			}
		}

		if (indexDirections[i] != -1)
		{ //it's still valid, so keep connecting via this point.
			recursiveIndex = G_RecursiveConnection(indexDirections[i], end, passWeight, traceCheck, baseHeight);
		}

		if (recursiveIndex != -1)
		{ //the result of the recursive check was valid, so return it.
			return recursiveIndex;
		}

		i++;
	}

	return recursiveIndex;
}

#ifdef DEBUG_NODE_FILE
void G_DebugNodeFile()
{
    fileHandle_t f;
    int i = 0;
    float placeX;
    const int bufferSize = 131072;
    char* fileString = (char*)BG_TempAlloc(bufferSize); // Allocate with BG_TempAlloc
    gentity_t *terrain = G_Find(NULL, FOFS(classname), "terrain");

    if (!fileString) {
        Com_Printf("Failed to allocate memory for fileString\n");
        return;
    }

    fileString[0] = '\0';
	
    placeX = terrain->r.absmin[0];

    while (i < nodenum)
    {
        Q_strcat(fileString, bufferSize, va("%i-%f ", i, nodetable[i].weight));
        placeX += DEFAULT_GRID_SPACING;

        if (placeX >= terrain->r.absmax[0])
        {
            Q_strcat(fileString, bufferSize, "\n");
            placeX = terrain->r.absmin[0];
        }
        i++;
    }

    trap_FS_FOpenFile("ROUTEDEBUG.txt", &f, FS_WRITE);
    trap_FS_Write(fileString, strlen(fileString), f);
    trap_FS_FCloseFile(f);

    BG_TempFree(bufferSize); // Free the memory using BG_TempFree
}


#endif

//#define ASCII_ART_DEBUG
//#define ASCII_ART_NODE_DEBUG

#ifdef ASCII_ART_DEBUG

#define ALLOWABLE_DEBUG_FILE_SIZE 1048576

void CreateAsciiTableRepresentation()
{ //Draw a text grid of the entire waypoint array (useful for debugging final waypoint placement)
	fileHandle_t f;
	int i = 0;
	int sP = 0;
	int placeX;
	int placeY;
	int oldX;
	int oldY;
	char fileString[ALLOWABLE_DEBUG_FILE_SIZE];
	char bChr = '+';
	gentity_t *terrain = G_Find( NULL, FOFS(classname), "terrain" );

	placeX = terrain->r.absmin[0];
	placeY = terrain->r.absmin[1];

	oldX = placeX-1;
	oldY = placeY-1;

	while (placeY < terrain->r.absmax[1])
	{
		while (placeX < terrain->r.absmax[0])
		{
			qboolean gotit = qfalse;

			i = 0;
			while (i < gWPNum)
			{
				if (((int)gWPArray[i]->origin[0] <= placeX && (int)gWPArray[i]->origin[0] > oldX) &&
					((int)gWPArray[i]->origin[1] <= placeY && (int)gWPArray[i]->origin[1] > oldY))
				{
					gotit = qtrue;
					break;
				}
				i++;
			}

			if (gotit)
			{
				if (gWPArray[i]->flags & WPFLAG_ONEWAY_FWD)
				{
					bChr = 'F';
				}
				else if (gWPArray[i]->flags & WPFLAG_ONEWAY_BACK)
				{
					bChr = 'B';
				}
				else
				{
					bChr = '+';
				}

				if (gWPArray[i]->index < 10)
				{
					fileString[sP] = bChr;
					fileString[sP+1] = '0';
					fileString[sP+2] = '0';
					fileString[sP+3] = va("%i", gWPArray[i]->index)[0];
				}
				else if (gWPArray[i]->index < 100)
				{
					char *vastore = va("%i", gWPArray[i]->index);

					fileString[sP] = bChr;
					fileString[sP+1] = '0';
					fileString[sP+2] = vastore[0];
					fileString[sP+3] = vastore[1];
				}
				else if (gWPArray[i]->index < 1000)
				{
					char *vastore = va("%i", gWPArray[i]->index);

					fileString[sP] = bChr;
					fileString[sP+1] = vastore[0];
					fileString[sP+2] = vastore[1];
					fileString[sP+3] = vastore[2];
				}
				else
				{
					fileString[sP] = 'X';
					fileString[sP+1] = 'X';
					fileString[sP+2] = 'X';
					fileString[sP+3] = 'X';
				}
			}
			else
			{
				fileString[sP] = '-';
				fileString[sP+1] = '-';
				fileString[sP+2] = '-';
				fileString[sP+3] = '-';
			}

			sP += 4;

			if (sP >= ALLOWABLE_DEBUG_FILE_SIZE-16)
			{
				break;
			}
			oldX = placeX;
			placeX += DEFAULT_GRID_SPACING;
		}

		placeX = terrain->r.absmin[0];
		oldX = placeX-1;
		fileString[sP] = '\n';
		sP++;

		if (sP >= ALLOWABLE_DEBUG_FILE_SIZE-16)
		{
			break;
		}

		oldY = placeY;
		placeY += DEFAULT_GRID_SPACING;
	}

	fileString[sP] = 0;

	trap_FS_FOpenFile("ROUTEDRAWN.txt", &f, FS_WRITE);
	trap_FS_Write(fileString, strlen(fileString), f);
	trap_FS_FCloseFile(f);
}

void CreateAsciiNodeTableRepresentation(int start, int end)
{ //draw a text grid of a single node path, from point A to Z.
	fileHandle_t f;
	int i = 0;
	int sP = 0;
	int placeX;
	int placeY;
	int oldX;
	int oldY;
	char fileString[ALLOWABLE_DEBUG_FILE_SIZE];
	gentity_t *terrain = G_Find( NULL, FOFS(classname), "terrain" );

	placeX = terrain->r.absmin[0];
	placeY = terrain->r.absmin[1];

	oldX = placeX-1;
	oldY = placeY-1;

	while (placeY < terrain->r.absmax[1])
	{
		while (placeX < terrain->r.absmax[0])
		{
			qboolean gotit = qfalse;

			i = 0;
			while (i < nodenum)
			{
				if (((int)nodetable[i].origin[0] <= placeX && (int)nodetable[i].origin[0] > oldX) &&
					((int)nodetable[i].origin[1] <= placeY && (int)nodetable[i].origin[1] > oldY))
				{
					gotit = qtrue;
					break;
				}
				i++;
			}

			if (gotit)
			{
				if (i == start)
				{ //beginning of the node trail
					fileString[sP] = 'A';
					fileString[sP+1] = 'A';
					fileString[sP+2] = 'A';
					fileString[sP+3] = 'A';
				}
				else if (i == end)
				{ //destination of the node trail
					fileString[sP] = 'Z';
					fileString[sP+1] = 'Z';
					fileString[sP+2] = 'Z';
					fileString[sP+3] = 'Z';
				}
				else if (nodetable[i].weight < 10)
				{
					fileString[sP] = '+';
					fileString[sP+1] = '0';
					fileString[sP+2] = '0';
					fileString[sP+3] = va("%f", nodetable[i].weight)[0];
				}
				else if (nodetable[i].weight < 100)
				{
					char *vastore = va("%f", nodetable[i].weight);

					fileString[sP] = '+';
					fileString[sP+1] = '0';
					fileString[sP+2] = vastore[0];
					fileString[sP+3] = vastore[1];
				}
				else if (nodetable[i].weight < 1000)
				{
					char *vastore = va("%f", nodetable[i].weight);

					fileString[sP] = '+';
					fileString[sP+1] = vastore[0];
					fileString[sP+2] = vastore[1];
					fileString[sP+3] = vastore[2];
				}
				else
				{
					fileString[sP] = 'X';
					fileString[sP+1] = 'X';
					fileString[sP+2] = 'X';
					fileString[sP+3] = 'X';
				}
			}
			else
			{
				fileString[sP] = '-';
				fileString[sP+1] = '-';
				fileString[sP+2] = '-';
				fileString[sP+3] = '-';
			}

			sP += 4;

			if (sP >= ALLOWABLE_DEBUG_FILE_SIZE-16)
			{
				break;
			}
			oldX = placeX;
			placeX += DEFAULT_GRID_SPACING;
		}

		placeX = terrain->r.absmin[0];
		oldX = placeX-1;
		fileString[sP] = '\n';
		sP++;

		if (sP >= ALLOWABLE_DEBUG_FILE_SIZE-16)
		{
			break;
		}

		oldY = placeY;
		placeY += DEFAULT_GRID_SPACING;
	}

	fileString[sP] = 0;

	trap_FS_FOpenFile("ROUTEDRAWN.txt", &f, FS_WRITE);
	trap_FS_Write(fileString, strlen(fileString), f);
	trap_FS_FCloseFile(f);
}
#endif

qboolean G_BackwardAttachment(int start, int finalDestination, int insertAfter)
{ //After creating a node path between 2 points, this function links the 2 points with actual waypoint data.
	int indexDirections[4]; //0 == down, 1 == up, 2 == left, 3 == right
	int i = 0;
	int lowestWeight = 9999;
	int desiredIndex = -1;
	vec2_t givenXY;

	givenXY[0] = nodetable[start].origin[0];
	givenXY[1] = nodetable[start].origin[1];
	givenXY[0] -= DEFAULT_GRID_SPACING;
	indexDirections[0] = G_NodeMatchingXY_BA(givenXY[0], givenXY[1], finalDestination);

	givenXY[0] = nodetable[start].origin[0];
	givenXY[1] = nodetable[start].origin[1];
	givenXY[0] += DEFAULT_GRID_SPACING;
	indexDirections[1] = G_NodeMatchingXY_BA(givenXY[0], givenXY[1], finalDestination);

	givenXY[0] = nodetable[start].origin[0];
	givenXY[1] = nodetable[start].origin[1];
	givenXY[1] -= DEFAULT_GRID_SPACING;
	indexDirections[2] = G_NodeMatchingXY_BA(givenXY[0], givenXY[1], finalDestination);

	givenXY[0] = nodetable[start].origin[0];
	givenXY[1] = nodetable[start].origin[1];
	givenXY[1] += DEFAULT_GRID_SPACING;
	indexDirections[3] = G_NodeMatchingXY_BA(givenXY[0], givenXY[1], finalDestination);

	while (i < 4)
	{
		if (indexDirections[i] != -1)
		{
			if (indexDirections[i] == finalDestination)
			{ //hooray, we've found the original point and linked all the way back to it.
				CreateNewWP_InsertUnder(nodetable[start].origin, 0, insertAfter);
				CreateNewWP_InsertUnder(nodetable[indexDirections[i]].origin, 0, insertAfter);
				return qtrue;
			}

			if (nodetable[indexDirections[i]].weight < lowestWeight && nodetable[indexDirections[i]].weight && !nodetable[indexDirections[i]].flags /*&& (nodetable[indexDirections[i]].origin[2]-64 < nodetable[start].origin[2])*/)
			{
				desiredIndex = indexDirections[i];
				lowestWeight = nodetable[indexDirections[i]].weight;
			}
		}
		i++;
	}

	if (desiredIndex != -1)
	{ //Create a waypoint here, and then recursively call this function for the next neighbor with the lowest weight.
		if (gWPNum < 3900)
		{
			CreateNewWP_InsertUnder(nodetable[start].origin, 0, insertAfter);
		}
		else
		{
#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
			Com_Printf("WAYPOINTS FULL\n");
#endif
			return qfalse;
		}

		nodetable[start].flags = 1;
		return G_BackwardAttachment(desiredIndex, finalDestination, insertAfter);
	}

	return qfalse;
}


#ifdef _DEBUG
#define PATH_TIME_DEBUG
#endif

void G_RMGPathing(void)
{ //Generate waypoint information on-the-fly for the random mission.
	float placeX, placeY, placeZ;
	int i = 0;
	int gridSpacing = DEFAULT_GRID_SPACING;
	int nearestIndex = 0;
	int nearestIndexForNext = 0;
#ifdef PATH_TIME_DEBUG
	int startTime = 0;
	int endTime = 0;
#endif
	vec3_t downVec, trMins, trMaxs;
	trace_t tr;
	gentity_t *terrain = G_Find( NULL, FOFS(classname), "terrain" );

	if (!terrain || !terrain->inuse || terrain->s.eType != ET_TERRAIN)
	{
		G_Printf("Error: RMG with no terrain!\n");
		return;
	}

#ifdef PATH_TIME_DEBUG
	startTime = trap_Milliseconds();
#endif

	nodenum = 0;
	memset(&nodetable, 0, sizeof(nodetable));

	VectorSet(trMins, -15, -15, DEFAULT_MINS_2);
	VectorSet(trMaxs, 15, 15, DEFAULT_MAXS_2);

	placeX = terrain->r.absmin[0];
	placeY = terrain->r.absmin[1];
	placeZ = terrain->r.absmax[2]-400;

	//skim through the entirety of the terrain limits and drop nodes, removing
	//nodes that start in solid or fall too high on the terrain.
	while (placeY < terrain->r.absmax[1])
	{
		if (nodenum >= MAX_NODETABLE_SIZE)
		{
			break;
		}

		while (placeX < terrain->r.absmax[0])
		{
			if (nodenum >= MAX_NODETABLE_SIZE)
			{
				break;
			}

			nodetable[nodenum].origin[0] = placeX;
			nodetable[nodenum].origin[1] = placeY;
			nodetable[nodenum].origin[2] = placeZ;

			VectorCopy(nodetable[nodenum].origin, downVec);
			downVec[2] -= 3000;
			trap_Trace(&tr, nodetable[nodenum].origin, trMins, trMaxs, downVec, ENTITYNUM_NONE, MASK_SOLID);

			if ((tr.entityNum >= ENTITYNUM_WORLD || g_entities[tr.entityNum].s.eType == ET_TERRAIN) && tr.endpos[2] < terrain->r.absmin[2]+750)
			{ //only drop nodes on terrain directly
				VectorCopy(tr.endpos, nodetable[nodenum].origin);
				nodenum++;
			}
			else
			{
				VectorClear(nodetable[nodenum].origin);
			}

			placeX += gridSpacing;
		}

		placeX = terrain->r.absmin[0];
		placeY += gridSpacing;
	}

#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	Com_Printf("NODE GRID PLACED ON TERRAIN\n");
#endif

	G_NodeClearForNext();

	//The grid has been placed down, now use it to connect the points in the level.
	while (i < gSpawnPointNum-1)
	{
		if (!gSpawnPoints[i] || !gSpawnPoints[i]->inuse || !gSpawnPoints[i+1] || !gSpawnPoints[i+1]->inuse)
		{
			i++;
			continue;
		}

		nearestIndex = G_NearestNodeToPoint(gSpawnPoints[i]->s.origin);
		nearestIndexForNext = G_NearestNodeToPoint(gSpawnPoints[i+1]->s.origin);

#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
		Com_Printf("%i GOT %i INDEX WITH %i INDEX FOR NEXT\n", nearestIndex, nearestIndexForNext);
#endif

		if (nearestIndex == -1 || nearestIndexForNext == -1)
		{ //Looks like there is no grid data near one of the points. Ideally, this will never happen.
			i++;
			continue;
		}

		if (nearestIndex == nearestIndexForNext)
		{ //Two spawn points on top of each other? We don't need to do both points, keep going until the next differs.
			i++;
			continue;
		}

		//So, nearestIndex is now the node for the spawn point we're on, and nearestIndexForNext is the
		//node we want to get to from here.

		//For now I am going to branch out mindlessly, but I will probably want to use some sort of A* algorithm
		//here to lessen the time taken.
		if (G_RecursiveConnection(nearestIndex, nearestIndexForNext, 0, qtrue, terrain->r.absmin[2]) != nearestIndexForNext)
		{ //failed to branch to where we want. Oh well, try it without trace checks.
			G_NodeClearForNext();

#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
			Com_Printf("FAILED RECURSIVE WITH TRACES\n");
#endif

			if (G_RecursiveConnection(nearestIndex, nearestIndexForNext, 0, qfalse, terrain->r.absmin[2]) != nearestIndexForNext)
			{ //still failed somehow. Just disregard this point.
#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
				Com_Printf("FAILED RECURSIVE -WITHOUT- TRACES (?!?!)\n");
#endif
				G_NodeClearForNext();
				i++;
				continue;
			}
		}

		//Now our node array is set up so that highest reasonable weight is the destination node, and 2 is next to the original index,
		//so trace back to that point.
		G_NodeClearFlags();

#ifdef ASCII_ART_DEBUG
#ifdef ASCII_ART_NODE_DEBUG
		CreateAsciiNodeTableRepresentation(nearestIndex, nearestIndexForNext);
#endif
#endif
		if (G_BackwardAttachment(nearestIndexForNext, nearestIndex, gWPNum-1))
		{ //successfully connected the trail from nearestIndex to nearestIndexForNext
			if (gSpawnPoints[i+1]->inuse && gSpawnPoints[i+1]->item &&
				gSpawnPoints[i+1]->item->giType == IT_TEAM)
			{ //This point is actually a CTF flag.
				if (gSpawnPoints[i+1]->item->giTag == PW_REDFLAG || gSpawnPoints[i+1]->item->giTag == PW_BLUEFLAG)
				{ //Place a waypoint on the flag next in the trail, so the nearest grid point will link to it.
					CreateNewWP_InsertUnder(gSpawnPoints[i+1]->s.origin, WPFLAG_NEVERONEWAY, gWPNum-1);
				}
			}

#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
			Com_Printf("BACKWARD ATTACHMENT %i SUCCESS\n", i);
#endif
		}
		else
		{
#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
			Com_Printf("BACKWARD ATTACHMENT FAILED\n");
#endif
			break;
		}

#ifdef DEBUG_NODE_FILE
		G_DebugNodeFile();
#endif

		G_NodeClearForNext();
		i++;
	}

#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	Com_Printf("FINISHED RMG AUTOPATH\n");
#endif

#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	Com_Printf("BEGINNING PATH REPAIR...\n");
#endif
	RepairPaths(qtrue); //this has different behaviour for RMG and will just flag all points one way that don't trace to each other.
#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	Com_Printf("FINISHED PATH REPAIR.\n");
#endif

#ifdef PATH_TIME_DEBUG
	endTime = trap_Milliseconds();

	G_Printf("Total routing time taken: %ims\n", (endTime - startTime));
#endif

#ifdef ASCII_ART_DEBUG
	CreateAsciiTableRepresentation();
#endif
}
void BeginAutoPathRoutine(void)
{ //Called for RMG levels.
	int i = 0;
	gentity_t *ent = NULL;
	vec3_t v;

	gSpawnPointNum = 0;

	CreateNewWP(vec3_origin, 0); //create a dummy waypoint to insert under

	while (i < level.num_entities)
	{
		ent = &g_entities[i];

		if (ent && ent->inuse && ent->classname && ent->classname[0] && !Q_stricmp(ent->classname, "info_player_deathmatch"))
		{
			if (ent->s.origin[2] < 1280)
			{ //h4x
				gSpawnPoints[gSpawnPointNum] = ent;
				gSpawnPointNum++;
			}
		}
		else if (ent && ent->inuse && ent->item && ent->item->giType == IT_TEAM &&
			(ent->item->giTag == PW_REDFLAG || ent->item->giTag == PW_BLUEFLAG))
		{ //also make it path to flags in CTF.
			gSpawnPoints[gSpawnPointNum] = ent;
			gSpawnPointNum++;
		}

		i++;
	}

	if (gSpawnPointNum < 1)
	{
		return;
	}

	G_RMGPathing();
#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	Com_Printf("LINKING PATHS...\n");
#endif
	
	//rww - Using a faster in-engine version because we're having to wait for this stuff to get done as opposed to just saving it once.
	trap_Bot_UpdateWaypoints(gWPNum, gWPArray);
	trap_Bot_CalculatePaths(g_RMG.integer);
	//CalculatePaths(); //make everything nice and connected

#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	Com_Printf("FINISHED LINKING PATHS.\n");
#endif

#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	Com_Printf("FLAGGING OBJECTS...\n");
#endif
	FlagObjects(); //currently only used for flagging waypoints nearest CTF flags
#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	Com_Printf("FINISHED FLAGGING OBJECTS.\n");
#endif

#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	Com_Printf("CALCULATING WAYPOINT DISTANCES...\n");
#endif
	i = 0;

	while (i < gWPNum-1)
	{ //disttonext is normally set on save, and when a file is loaded. For RMG we must do it after calc'ing.
		VectorSubtract(gWPArray[i]->origin, gWPArray[i+1]->origin, v);
		gWPArray[i]->disttonext = VectorLength(v);
		i++;
	}
#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	Com_Printf("FINISHED CALCULATING.\n");
#endif

#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	Com_Printf("FINAL STEP...\n");
#endif
	RemoveWP(); //remove the dummy point at the end of the trail
#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	Com_Printf("COMPLETE.\n");
#endif

#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	if (gWPNum >= 4096-1)
	{
		Com_Printf("%i waypoints say that YOU ARE A TERRIBLE MAN.\n", gWPNum);
	}
#endif
}

extern vmCvar_t bot_normgpath;

void LoadPath_ThisLevel(void)
{
	//[RawMapName]
	//vmCvar_t	mapname;
	//[/RawMapName]
	int			i = 0;
	gentity_t	*ent = NULL;

	//[RawMapName]
	//trap_Cvar_Register( &mapname, "mapname", "", CVAR_SERVERINFO | CVAR_ROM );
	//[/RawMapName]

	if (g_RMG.integer)
	{ //If RMG, generate the path on-the-fly
		trap_Cvar_Register(&bot_normgpath, "bot_normgpath", "1", CVAR_CHEAT);
		//note: This is disabled for now as I'm using standard bot nav
		//on premade terrain levels.

		if (!bot_normgpath.integer)
		{ //autopath the random map
			BeginAutoPathRoutine();
		}
		else
		{ //try loading standard nav data
			//[RawMapName]
			LoadPathData(level.rawmapname);
			//LoadPathData(mapname.string);
			//[/RawMapName]
		}

		gLevelFlags |= LEVELFLAG_NOPOINTPREDICTION;
	}
	else
	{
		//[RawMapName]
		if (LoadPathData(level.rawmapname) == 2)
		//if (LoadPathData(mapname.string) == 2)
		//[/RawMapName]
		{
			//enter "edit" mode if cheats enabled?
		}
	}

	trap_Cvar_Update(&bot_wp_edit);

	//[BotTweaks]
	if (bot_wp_edit.integer) {
		gBotEdit = 1;
	} else {
		gBotEdit = 0;
	}
	/*if (bot_wp_edit.value)
	{
		gBotEdit = 1;
	}
	else
	{
		gBotEdit = 0;
	}*/
	//[/BotTweaks]

	//set the flag entities
	while (i < level.num_entities)
	{
		ent = &g_entities[i];

		if (ent && ent->inuse && ent->classname)
		{
			if (!eFlagRed && strcmp(ent->classname, "team_CTF_redflag") == 0)
			{
				eFlagRed = ent;
			}
			else if (!eFlagBlue && strcmp(ent->classname, "team_CTF_blueflag") == 0)
			{
				eFlagBlue = ent;
			}

			if (eFlagRed && eFlagBlue)
			{
				break;
			}
		}

		i++;
	}

#ifdef PAINFULLY_DEBUGGING_THROUGH_VM
	Com_Printf("BOT PATHING IS COMPLETE.\n");
#endif
}

gentity_t *GetClosestSpawn(gentity_t *ent)
{
	gentity_t	*spawn;
	gentity_t	*closestSpawn = NULL;
	float		closestDist = -1;
	int			i = MAX_CLIENTS;

	spawn = NULL;

	while (i < level.num_entities)
	{
		spawn = &g_entities[i];

		if (spawn && spawn->inuse && (!Q_stricmp(spawn->classname, "info_player_start") || !Q_stricmp(spawn->classname, "info_player_deathmatch")) )
		{
			float checkDist;
			vec3_t vSub;

			VectorSubtract(ent->client->ps.origin, spawn->r.currentOrigin, vSub);
			checkDist = VectorLength(vSub);

			if (closestDist == -1 || checkDist < closestDist)
			{
				closestSpawn = spawn;
				closestDist = checkDist;
			}
		}

		i++;
	}

	return closestSpawn;
}

gentity_t *GetNextSpawnInIndex(gentity_t *currentSpawn)
{
	gentity_t	*spawn;
	gentity_t	*nextSpawn = NULL;
	int			i = currentSpawn->s.number+1;

	spawn = NULL;

	while (i < level.num_entities)
	{
		spawn = &g_entities[i];

		if (spawn && spawn->inuse && (!Q_stricmp(spawn->classname, "info_player_start") || !Q_stricmp(spawn->classname, "info_player_deathmatch")) )
		{
			nextSpawn = spawn;
			break;
		}

		i++;
	}

	if (!nextSpawn)
	{ //loop back around to 0
		i = MAX_CLIENTS;

		while (i < level.num_entities)
		{
			spawn = &g_entities[i];

			if (spawn && spawn->inuse && (!Q_stricmp(spawn->classname, "info_player_start") || !Q_stricmp(spawn->classname, "info_player_deathmatch")) )
			{
				nextSpawn = spawn;
				break;
			}

			i++;
		}
	}

	return nextSpawn;
}

//[BotTweaks]
void UpdateEditorMode(void) {
	if (bot_wp_edit.integer) {
		gBotEdit = 1;
	} else {
		gBotEdit = 0;
	}
}
//[/BotTweaks]

int AcceptBotCommand(char *cmd, gentity_t *pl)
{
	int OptionalArgument, i;
	int FlagsFromArgument;
	char *OptionalSArgument, *RequiredSArgument;

	if (!gBotEdit)
	{
		return 0;
	}

	OptionalArgument = 0;
	i = 0;
	FlagsFromArgument = 0;
	OptionalSArgument = NULL;
	RequiredSArgument = NULL;

	//if a waypoint editing related command is issued, bots will deactivate.
	//once bot_wp_save is issued and the trail is recalculated, bots will activate again.

	//[BotTweaks]
	//only the current active bot_wp_editornumber.integer player can use the edit commands.
	//this is to prevent cheating, which I can see happening if I'm editing the waypoints
	//during matches online.
	trap_Cvar_Update(&bot_wp_editornumber);

	if (!pl || !pl->client || pl->s.number != bot_wp_editornumber.integer)
	//if (!pl || !pl->client)
	//[/BotTweaks]
	{
		return 0;
	}

	if (Q_stricmp (cmd, "bot_wp_cmdlist") == 0) //lists all the bot waypoint commands.
	{
		//[BotTweaks]
		//transmit the message to the current waypoint editor client.
		trap_SendServerCommand( bot_wp_editornumber.integer, va("print \"%sbot_wp_add%s - Add a waypoint (optional int parameter will insert the point after the specified waypoint index in a trail)\n\n", S_COLOR_YELLOW, S_COLOR_WHITE));
		trap_SendServerCommand( bot_wp_editornumber.integer, va("print \"%sbot_wp_rem%s - Remove a waypoint (removes last unless waypoint index is specified as a parameter)\n\n", S_COLOR_YELLOW, S_COLOR_WHITE));
		trap_SendServerCommand( bot_wp_editornumber.integer, va("print \"%sbot_wp_addflagged%s - Same as wp_add, but adds a flagged point (type bot_wp_addflagged for help)\n\n", S_COLOR_YELLOW, S_COLOR_WHITE));
		trap_SendServerCommand( bot_wp_editornumber.integer, va("print \"%sbot_wp_switchflags%s - Switches flags on an existing waypoint (type bot_wp_switchflags for help)\n\n", S_COLOR_YELLOW, S_COLOR_WHITE));
		trap_SendServerCommand( bot_wp_editornumber.integer, va("print \"%sbot_wp_tele%s - Teleport yourself to the specified waypoint's location\n\n", S_COLOR_YELLOW, S_COLOR_WHITE));
		trap_SendServerCommand( bot_wp_editornumber.integer, va("print \"%sbot_wp_killoneways%s - Removes oneway (backward and forward) flags on all waypoints in the level\n\n", S_COLOR_YELLOW, S_COLOR_WHITE));
		trap_SendServerCommand( bot_wp_editornumber.integer, va("print \"%sbot_wp_save%s - Saves all waypoint data into a file for later use\n", S_COLOR_YELLOW, S_COLOR_WHITE));
		//G_Printf(S_COLOR_YELLOW "bot_wp_add" S_COLOR_WHITE " - Add a waypoint (optional int parameter will insert the point after the specified waypoint index in a trail)\n\n");
		//G_Printf(S_COLOR_YELLOW "bot_wp_rem" S_COLOR_WHITE " - Remove a waypoint (removes last unless waypoint index is specified as a parameter)\n\n");
		//G_Printf(S_COLOR_YELLOW "bot_wp_addflagged" S_COLOR_WHITE " - Same as wp_add, but adds a flagged point (type bot_wp_addflagged for help)\n\n");
		//G_Printf(S_COLOR_YELLOW "bot_wp_switchflags" S_COLOR_WHITE " - Switches flags on an existing waypoint (type bot_wp_switchflags for help)\n\n");
		//G_Printf(S_COLOR_YELLOW "bot_wp_tele" S_COLOR_WHITE " - Teleport yourself to the specified waypoint's location\n");
		//G_Printf(S_COLOR_YELLOW "bot_wp_killoneways" S_COLOR_WHITE " - Removes oneway (backward and forward) flags on all waypoints in the level\n\n");
		//G_Printf(S_COLOR_YELLOW "bot_wp_save" S_COLOR_WHITE " - Saves all waypoint data into a file for later use\n");
		//[/BotTweaks]

		return 1;
	}

	if (Q_stricmp (cmd, "bot_wp_add") == 0)
	{
		gDeactivated = 1;
		OptionalSArgument = ConcatArgs( 1 );

		if (OptionalSArgument)
		{
			OptionalArgument = atoi(OptionalSArgument);
		}

		if (OptionalSArgument && OptionalSArgument[0])
		{
			CreateNewWP_InTrail(pl->client->ps.origin, 0, OptionalArgument);
		}
		else
		{
			CreateNewWP(pl->client->ps.origin, 0);
		}
		return 1;
	}

	if (Q_stricmp (cmd, "bot_wp_rem") == 0)
	{
		gDeactivated = 1;

		OptionalSArgument = ConcatArgs( 1 );

		if (OptionalSArgument)
		{
			OptionalArgument = atoi(OptionalSArgument);
		}

		if (OptionalSArgument && OptionalSArgument[0])
		{
			RemoveWP_InTrail(OptionalArgument);
		}
		else
		{
			RemoveWP();
		}

		return 1;
	}

	if (Q_stricmp (cmd, "bot_wp_tele") == 0)
	{
		gDeactivated = 1;
		OptionalSArgument = ConcatArgs( 1 );

		if (OptionalSArgument)
		{
			OptionalArgument = atoi(OptionalSArgument);
		}

		if (OptionalSArgument && OptionalSArgument[0])
		{
			TeleportToWP(pl, OptionalArgument);
		}
		else
		{	//[BotTweaks]
			//send bot editor mesages to the approprate client.
			trap_SendServerCommand( bot_wp_editornumber.integer, va("print \"%sYou didn't specify an index. Assuming last.\n", S_COLOR_YELLOW));
			//G_Printf(S_COLOR_YELLOW "You didn't specify an index. Assuming last.\n");
			//[/BotTweaks]
			TeleportToWP(pl, gWPNum-1);
		}
		return 1;
	}

	if (Q_stricmp (cmd, "bot_wp_spawntele") == 0)
	{
		gentity_t *closestSpawn = GetClosestSpawn(pl);

		if (!closestSpawn)
		{ //There should always be a spawn point..
			return 1;
		}

		closestSpawn = GetNextSpawnInIndex(closestSpawn);

		if (closestSpawn)
		{
			VectorCopy(closestSpawn->r.currentOrigin, pl->client->ps.origin);
		}
		return 1;
	}

	if (Q_stricmp (cmd, "bot_wp_addflagged") == 0)
	{
		gDeactivated = 1;

		RequiredSArgument = ConcatArgs( 1 );

		if (!RequiredSArgument || !RequiredSArgument[0])
		{
			//[BotTweaks]
			//send bot editor mesages to the approprate client.
			trap_SendServerCommand( bot_wp_editornumber.integer, va("print \"%sFlag string needed for bot_wp_addflagged\nj - Jump point\nd - Duck point\nc - Snipe or camp standing\nf - Wait for func\nm - Do not move to when func is under\ns - Snipe or camp\nx - Oneway, forward\ny - Oneway, back\ng - Mission goal\nn - No visibility\nExample (for a point the bot would jump at, and reverse on when traveling a trail backwards):\nq - Destory Func Point\nr - Red Team Only Point\nb - Blue Team Only Point\np - Force Push Point\no - Force Pull Point\nbot_wp_addflagged jx\n", S_COLOR_YELLOW));
			//G_Printf(S_COLOR_YELLOW "Flag string needed for bot_wp_addflagged\nj - Jump point\nd - Duck point\nc - Snipe or camp standing\nf - Wait for func\nm - Do not move to when func is under\ns - Snipe or camp\nx - Oneway, forward\ny - Oneway, back\ng - Mission goal\nn - No visibility\nExample (for a point the bot would jump at, and reverse on when traveling a trail backwards):\nbot_wp_addflagged jx\n");
			//[/BotTweaks]
			return 1;
		}

		while (RequiredSArgument[i])
		{
			if (RequiredSArgument[i] == 'j')
			{
				FlagsFromArgument |= WPFLAG_JUMP;
			}
			else if (RequiredSArgument[i] == 'd')
			{
				FlagsFromArgument |= WPFLAG_DUCK;
			}
			else if (RequiredSArgument[i] == 'c')
			{
				FlagsFromArgument |= WPFLAG_SNIPEORCAMPSTAND;
			}
			else if (RequiredSArgument[i] == 'f')
			{
				FlagsFromArgument |= WPFLAG_WAITFORFUNC;
			}
			else if (RequiredSArgument[i] == 's')
			{
				FlagsFromArgument |= WPFLAG_SNIPEORCAMP;
			}
			else if (RequiredSArgument[i] == 'x')
			{
				FlagsFromArgument |= WPFLAG_ONEWAY_FWD;
			}
			else if (RequiredSArgument[i] == 'y')
			{
				FlagsFromArgument |= WPFLAG_ONEWAY_BACK;
			}
			else if (RequiredSArgument[i] == 'g')
			{
				FlagsFromArgument |= WPFLAG_GOALPOINT;
			}
			else if (RequiredSArgument[i] == 'n')
			{
				FlagsFromArgument |= WPFLAG_NOVIS;
			}
			else if (RequiredSArgument[i] == 'm')
			{
				FlagsFromArgument |= WPFLAG_NOMOVEFUNC;
			}
			//[TABBot]
			else if (RequiredSArgument[i] == 'q')
			{
				FlagsFromArgument |= WPFLAG_DESTROY_FUNCBREAK;
			}
			else if (RequiredSArgument[i] == 'r')
			{
				FlagsFromArgument |= WPFLAG_REDONLY;
			}
			else if (RequiredSArgument[i] == 'b')
			{
				FlagsFromArgument |= WPFLAG_BLUEONLY;
			}
			else if (RequiredSArgument[i] == 'p')
			{
				FlagsFromArgument |= WPFLAG_FORCEPUSH;
			}
			else if (RequiredSArgument[i] == 'o')
			{
				FlagsFromArgument |= WPFLAG_FORCEPULL;
			}
			//[/TABBot]

			i++;
		}

		OptionalSArgument = ConcatArgs( 2 );

		if (OptionalSArgument)
		{
			OptionalArgument = atoi(OptionalSArgument);
		}

		if (OptionalSArgument && OptionalSArgument[0])
		{
			CreateNewWP_InTrail(pl->client->ps.origin, FlagsFromArgument, OptionalArgument);
		}
		else
		{
			CreateNewWP(pl->client->ps.origin, FlagsFromArgument);
		}
		return 1;
	}

	if (Q_stricmp (cmd, "bot_wp_switchflags") == 0)
	{
		gDeactivated = 1;

		RequiredSArgument = ConcatArgs( 1 );

		if (!RequiredSArgument || !RequiredSArgument[0])
		{
			//[BotTweaks]
			//send bot editor mesages to the approprate client.
			trap_SendServerCommand( bot_wp_editornumber.integer, va("print \"%sFlag string needed for bot_wp_switchflags\nType bot_wp_addflagged for a list of flags and their corresponding characters, or use 0 for no flags.\nSyntax: bot_wp_switchflags <flags> <n>\n", S_COLOR_YELLOW));
			//G_Printf(S_COLOR_YELLOW "Flag string needed for bot_wp_switchflags\nType bot_wp_addflagged for a list of flags and their corresponding characters, or use 0 for no flags.\nSyntax: bot_wp_switchflags <flags> <n>\n");
			//[/BotTweaks]
			return 1;
		}

		while (RequiredSArgument[i])
		{
			if (RequiredSArgument[i] == 'j')
			{
				FlagsFromArgument |= WPFLAG_JUMP;
			}
			else if (RequiredSArgument[i] == 'd')
			{
				FlagsFromArgument |= WPFLAG_DUCK;
			}
			else if (RequiredSArgument[i] == 'c')
			{
				FlagsFromArgument |= WPFLAG_SNIPEORCAMPSTAND;
			}
			else if (RequiredSArgument[i] == 'f')
			{
				FlagsFromArgument |= WPFLAG_WAITFORFUNC;
			}
			else if (RequiredSArgument[i] == 's')
			{
				FlagsFromArgument |= WPFLAG_SNIPEORCAMP;
			}
			else if (RequiredSArgument[i] == 'x')
			{
				FlagsFromArgument |= WPFLAG_ONEWAY_FWD;
			}
			else if (RequiredSArgument[i] == 'y')
			{
				FlagsFromArgument |= WPFLAG_ONEWAY_BACK;
			}
			else if (RequiredSArgument[i] == 'g')
			{
				FlagsFromArgument |= WPFLAG_GOALPOINT;
			}
			else if (RequiredSArgument[i] == 'n')
			{
				FlagsFromArgument |= WPFLAG_NOVIS;
			}
			else if (RequiredSArgument[i] == 'm')
			{
				FlagsFromArgument |= WPFLAG_NOMOVEFUNC;
			}
			//[TABBot]
			else if (RequiredSArgument[i] == 'q')
			{
				FlagsFromArgument |= WPFLAG_DESTROY_FUNCBREAK;
			}
			else if (RequiredSArgument[i] == 'r')
			{
				FlagsFromArgument |= WPFLAG_REDONLY;
			}
			else if (RequiredSArgument[i] == 'b')
			{
				FlagsFromArgument |= WPFLAG_BLUEONLY;
			}
			else if (RequiredSArgument[i] == 'p')
			{
				FlagsFromArgument |= WPFLAG_FORCEPUSH;
			}
			else if (RequiredSArgument[i] == 'o')
			{
				FlagsFromArgument |= WPFLAG_FORCEPULL;
			}
			//[/TABBot]

			i++;
		}

		OptionalSArgument = ConcatArgs( 2 );

		if (OptionalSArgument)
		{
			OptionalArgument = atoi(OptionalSArgument);
		}

		if (OptionalSArgument && OptionalSArgument[0])
		{
			WPFlagsModify(OptionalArgument, FlagsFromArgument);
		}
		else
		{
			//[BotTweaks]
			//send bot editor mesages to the approprate client.
			trap_SendServerCommand( bot_wp_editornumber.integer, va("print \"%sWaypoint number (to modify) needed for bot_wp_switchflags\nSyntax: bot_wp_switchflags <flags> <n>\n", S_COLOR_YELLOW));
			//G_Printf(S_COLOR_YELLOW "Waypoint number (to modify) needed for bot_wp_switchflags\nSyntax: bot_wp_switchflags <flags> <n>\n");
			//[/BotTweaks]
		}
		return 1;
	}

	if (Q_stricmp (cmd, "bot_wp_killoneways") == 0)
	{
		i = 0;

		while (i < gWPNum)
		{
			if (gWPArray[i] && gWPArray[i]->inuse)
			{
				if (gWPArray[i]->flags & WPFLAG_ONEWAY_FWD)
				{
					gWPArray[i]->flags -= WPFLAG_ONEWAY_FWD;
				}
				if (gWPArray[i]->flags & WPFLAG_ONEWAY_BACK)
				{
					gWPArray[i]->flags -= WPFLAG_ONEWAY_BACK;
				}
			}

			i++;
		}

		return 1;
	}

	if (Q_stricmp (cmd, "bot_wp_save") == 0)
	{
		gDeactivated = 0;
		//[RawMapName]
		//trap_Cvar_Register( &mapname, "mapname", "", CVAR_SERVERINFO | CVAR_ROM );
		//SavePathData(mapname.string);
		SavePathData(level.rawmapname);
		return 1;
	}

	return 0;
}

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_ai_wpnav
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_ai_wpnav
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */

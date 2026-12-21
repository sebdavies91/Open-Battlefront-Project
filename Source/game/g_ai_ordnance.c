/* Shared bot/NPC explosive decisions. Projectiles retain their native weapon
 * damage, option effects and ammunition costs. Transient aiming state is not
 * part of playerState or the native save layout. */
#include "g_local.h"
#include "g_ICARUScb.h"
#include "w_saber.h"

#define AI_ORDNANCE_DECISION_MS 400
#define AI_ORDNANCE_RETRY_MS 600
#define AI_ORDNANCE_THROW_MS 5000
#define AI_ORDNANCE_BUSY_MS 2500
#define AI_ORDNANCE_MARGIN 64.0f
#define AI_DEPLOYABLE_LIFETIME 30000

typedef struct {
	int weapon;
	vec3_t start, velocity, angles, impact;
	float flightTime;
} aiOrdnancePlan_t;

typedef struct {
	gclient_t *client;
	int generation, spawnCount, lastTime, lastAimTime;
	int nextDecision, nextAttack, reservedAt, alignedAt, nextPlan;
	int weapon, enemyNum, enemyGeneration;
	aiOrdnancePlan_t plan;
} aiOrdnanceState_t;

static aiOrdnanceState_t aiOrdnance[MAX_GENTITIES];

extern void laserTrapExplode( gentity_t *self );
extern void laserTrapStick( gentity_t *ent, vec3_t endpos, vec3_t normal );
extern void charge_stick( gentity_t *self, gentity_t *other, trace_t *trace );
extern void DetPackBlow( gentity_t *self );
extern void G_BounceObject( gentity_t *ent, trace_t *trace );
void G_AIDeployableTouch( gentity_t *ent, gentity_t *other, trace_t *trace );

static qboolean AI_LiveActor( const gentity_t *ent )
{
	return ent && ent->inuse && ent->client && ent->health > 0 &&
		ent->client->ps.stats[STAT_HEALTH] > 0 &&
		ent->client->ps.pm_type != PM_DEAD &&
		(ent->NPC || (ent->client->sess.sessionTeam != TEAM_SPECTATOR &&
		 ent->client->tempSpectate <= level.time));
}

static qboolean AI_Autonomous( gentity_t *self )
{
	if ( !AI_LiveActor(self) || (!self->NPC && !(self->r.svFlags & SVF_BOT)) ||
		self->client->ps.pm_type != PM_NORMAL || self->client->noclip ||
		level.intermissiontime || self->s.m_iVehicleNum || self->m_pVehicle ||
		self->client->ps.emplacedIndex ||
		(self->client->ps.eFlags2 & EF2_HELD_BY_MONSTER) )
		return qfalse;
	if ( self->NPC && (Q3_RemoteControlled(self) || self->next_roff_time > level.time ||
		self->NPC->surrenderTime > level.time ||
		(self->NPC->scriptFlags & (SCF_DONT_FIRE | SCF_FIRE_WEAPON | SCF_FIRE_WEAPON_NO_ANIM |
		 SCF_IGNORE_ENEMIES | SCF_FORCED_MARCH))) ) return qfalse;
	return qtrue;
}

static qboolean AI_Enemy( gentity_t *self, gentity_t *enemy )
{
	if ( !AI_LiveActor(enemy) || enemy == self || !enemy->takedamage ||
		(enemy->flags & (FL_DONT_SHOOT | FL_NOTARGET | FL_GODMODE)) ||
		enemy->client->ps.powerups[PW_CLOAKED] || OnSameTeam(self, enemy) ||
		enemy->client->playerTeam == NPCTEAM_NEUTRAL ) return qfalse;
	if ( enemy->NPC && (enemy->NPC->surrenderTime > level.time ||
		(enemy->NPC->scriptFlags & SCF_FORCED_MARCH)) ) return qfalse;
	return qtrue;
}

static int AI_WeaponSkill( int weapon )
{
	switch ( weapon ) {
	case WP_THERMAL: return SK_THERMAL;
	case WP_TRIP_MINE: return SK_TRIPMINE;
	case WP_DET_PACK: return SK_DETPACK;
	default: return -1;
	}
}

static qboolean AI_HasExplosive( gentity_t *self, int weapon )
{
	int skill = AI_WeaponSkill(weapon);
	return skill >= 0 && self->client->skillLevel[skill] >= FORCE_LEVEL_1 &&
		(self->client->ps.stats[STAT_WEAPONS] & (1 << weapon)) &&
		self->client->ps.ammo[weaponData[weapon].ammoIndex] > 0;
}

void G_AIOrdnanceReset( gentity_t *self )
{
	if ( !self ) memset(aiOrdnance, 0, sizeof(aiOrdnance));
	else {
		/* Client slots can still have s.number == 0 before ClientConnect. */
		uintptr_t address = (uintptr_t)self, first = (uintptr_t)g_entities;
		if ( address >= first && address < first + sizeof(g_entities) &&
			(address - first) % sizeof(gentity_t) == 0 )
			memset(&aiOrdnance[(address - first) / sizeof(gentity_t)], 0, sizeof(aiOrdnance[0]));
	}
}

static void AI_Cancel( aiOrdnanceState_t *state )
{
	state->weapon = WP_NONE;
	state->reservedAt = state->alignedAt = 0;
	state->enemyNum = ENTITYNUM_NONE;
}

void G_AIOrdnanceCancel( gentity_t *self )
{
	/* Script/manual ownership cancels only the transient aim reservation.
	 * Autonomous loss of a target uses Update(NULL) to cancel a throw charge. */
	uintptr_t address = (uintptr_t)self, first = (uintptr_t)g_entities;
	if ( address >= first && address < first + sizeof(g_entities) &&
		(address - first) % sizeof(gentity_t) == 0 )
		AI_Cancel(&aiOrdnance[(address - first) / sizeof(gentity_t)]);
}

static float AI_BlastDistanceSquared( const gentity_t *actor, const vec3_t point, float seconds )
{
	vec3_t distance;
	int i;
	/* Match G_RadiusDamage's nearest collision-bound distance. Large actors
	 * can overlap a blast even when their center is outside its radius. */
	for ( i = 0; i < 3; ++i ) {
		float shift = seconds * actor->client->ps.velocity[i];
		float low = actor->r.absmin[i] + shift, high = actor->r.absmax[i] + shift;
		distance[i] = point[i] < low ? low - point[i] : (point[i] > high ? point[i] - high : 0);
	}
	return VectorLengthSquared(distance);
}

/* Conservative blast guard includes allies behind cover: actors can move
 * before detonation. The bounded arena query fails closed if saturated. */
static qboolean AI_BlastClear( gentity_t *owner, const vec3_t point, float radius,
	float predictSeconds, qboolean protectOwner )
{
	vec3_t mins, maxs;
	int *entities, count, i;
	const int bytes = OBP_MAX_SPATIAL_QUERY_ENTITIES * sizeof(int);
	float guard = radius + AI_ORDNANCE_MARGIN;
	if ( protectOwner ) {
		if ( AI_BlastDistanceSquared(owner, point, 0) < guard * guard ||
			AI_BlastDistanceSquared(owner, point, predictSeconds) < guard * guard ) return qfalse;
	}
	for ( i = 0; i < 3; ++i ) { mins[i] = point[i] - guard - 256; maxs[i] = point[i] + guard + 256; }
	entities = (int *)BG_TempAlloc(bytes);
	if ( !entities ) return qfalse;
	count = trap_EntitiesInBox(mins, maxs, entities, OBP_MAX_SPATIAL_QUERY_ENTITIES);
	if ( count >= OBP_MAX_SPATIAL_QUERY_ENTITIES ) { BG_TempFree(bytes); return qfalse; }
	for ( i = 0; i < count; ++i ) {
		gentity_t *other;
		int n = entities[i];
		if ( n < 0 || n >= ENTITYNUM_WORLD ) continue;
		other = &g_entities[n];
		if ( other == owner || !AI_LiveActor(other) ) continue;
		if ( !OnSameTeam(owner, other) && other->client->playerTeam != NPCTEAM_NEUTRAL &&
			!(other->flags & FL_DONT_SHOOT) ) continue;
		if ( AI_BlastDistanceSquared(other, point, 0) < guard * guard ||
			AI_BlastDistanceSquared(other, point, predictSeconds) < guard * guard ) {
			BG_TempFree(bytes); return qfalse;
		}
	}
	BG_TempFree(bytes);
	return qtrue;
}

static void AI_ThrowStart( gentity_t *self, vec3_t start )
{
	VectorCopy(self->r.currentOrigin, start);
	start[2] += self->client->ps.viewheight;
}

static qboolean AI_VisibleEnemy( gentity_t *self, gentity_t *enemy )
{
	vec3_t start, end;
	trace_t tr;
	AI_ThrowStart(self, start);
	VectorCopy(enemy->r.currentOrigin, end);
	end[2] += enemy->client->ps.viewheight * 0.5f;
	trap_Trace(&tr, start, NULL, NULL, end, self->s.number, MASK_SHOT);
	return !tr.startsolid && !tr.allsolid && (tr.fraction == 1.0f || tr.entityNum == enemy->s.number);
}

static qboolean AI_ArcClear( gentity_t *self, gentity_t *enemy, const vec3_t start,
	const vec3_t velocity, float flight, const vec3_t goal, vec3_t impact )
{
	vec3_t previous, point, mins = {-3,-3,-3}, maxs = {3,3,3};
	trace_t tr;
	int step, steps = (int)ceil(flight / 0.08f);
	if ( steps < 1 ) steps = 1;
	if ( steps > 24 ) return qfalse;
	VectorCopy(start, previous);
	for ( step = 1; step <= steps; ++step ) {
		float t = flight * step / steps;
		VectorMA(start, t, velocity, point);
		point[2] -= 0.5f * DEFAULT_GRAVITY * t * t;
		trap_Trace(&tr, previous, mins, maxs, point, self->s.number, MASK_SHOT);
		if ( tr.startsolid || tr.allsolid ) return qfalse;
		if ( tr.fraction < 1.0f ) {
			if ( tr.entityNum == enemy->s.number ||
				(tr.entityNum == ENTITYNUM_WORLD && tr.plane.normal[2] > 0.7f &&
				 DistanceSquared(tr.endpos, goal) < 96.0f * 96.0f) ) {
				VectorCopy(tr.endpos, impact); return qtrue;
			}
			return qfalse;
		}
		VectorCopy(point, previous);
	}
	VectorCopy(previous, impact);
	return qtrue;
}

static int AI_OwnDeployables( gentity_t *self, int weapon )
{
	gentity_t *found = NULL;
	const char *name = weapon == WP_TRIP_MINE ? "laserTrap" : "detpack";
	int count = 0;
	while ( (found = G_Find(found, FOFS(classname), name)) != NULL ) {
		if ( found->parent == self && ++count >= 2 ) return count;
	}
	return count;
}

static qboolean AI_ThrowPlan( gentity_t *self, gentity_t *enemy, int weapon, aiOrdnancePlan_t *plan )
{
	vec3_t target, base, horizontal, groundEnd, extra, extraImpact;
	float distance, limit, flight, speed;
	int trial;
	trace_t floor;
	qboolean thermal = weapon == WP_THERMAL;
	if ( !AI_HasExplosive(self, weapon) || g_gravity.value <= 0 ) return qfalse;
	if ( !thermal && AI_OwnDeployables(self, weapon) >= 2 ) return qfalse;
	AI_ThrowStart(self, plan->start);
	VectorSubtract(enemy->r.currentOrigin, self->r.currentOrigin, horizontal);
	horizontal[2] = 0;
	distance = VectorNormalize(horizontal);
	if ( thermal ) {
		if ( distance < 600 || distance > 1250 ) return qfalse;
	} else if ( distance < 100 || distance > 900 ) return qfalse;
	limit = thermal ? TD_VELOCITY : (weapon == WP_TRIP_MINE ? 512.0f : 300.0f);
	for ( trial = 0; trial < 9; ++trial ) {
		flight = 0.45f + trial * 0.15f;
		if ( thermal ) {
			VectorMA(enemy->r.currentOrigin, flight, enemy->client->ps.velocity, target);
		} else {
			/* Native mines/packs are short throws. Place in the approach lane;
			 * their AI fuse waits for a hostile AND a safe owner/ally distance. */
			float placeDist = weapon == WP_TRIP_MINE ? 250.0f : 120.0f;
			if ( distance < placeDist ) placeDist = distance;
			VectorMA(self->r.currentOrigin, placeDist, horizontal, target);
		}
		VectorCopy(target, groundEnd);
		target[2] += 64;
		groundEnd[2] -= 128;
		trap_Trace(&floor, target, NULL, NULL, groundEnd, self->s.number, MASK_SOLID);
		if ( floor.startsolid || floor.allsolid || floor.fraction >= 1.0f || floor.plane.normal[2] < 0.7f ) continue;
		VectorCopy(floor.endpos, target); target[2] += 4;
		VectorSubtract(target, plan->start, plan->velocity);
		VectorScale(plan->velocity, 1.0f / flight, plan->velocity);
		plan->velocity[2] += 0.5f * DEFAULT_GRAVITY * flight;
		VectorCopy(plan->velocity, base);
		if ( thermal ) base[2] -= 120;
		speed = VectorLength(base);
		if ( speed > limit || speed < (thermal ? TD_VELOCITY * 0.15f : 40.0f) ) continue;
		if ( !AI_ArcClear(self, enemy, plan->start, plan->velocity, flight, target, plan->impact) ) continue;
		if ( !AI_BlastClear(self, plan->impact, 512, flight, thermal) ) continue;
		if ( thermal && self->client->skillLevel[SK_THERMAL] == FORCE_LEVEL_3 ) {
			VectorCopy(plan->velocity, extra); extra[1] -= 30;
			if ( !AI_ArcClear(self, enemy, plan->start, extra, flight, target, extraImpact) ||
				!AI_BlastClear(self, extraImpact, 512, flight, qtrue) ) continue;
			extra[1] += 60;
			if ( !AI_ArcClear(self, enemy, plan->start, extra, flight, target, extraImpact) ||
				!AI_BlastClear(self, extraImpact, 512, flight, qtrue) ) continue;
		}
		plan->weapon = weapon;
		plan->flightTime = flight;
		vectoangles(base, plan->angles);
		return qtrue;
	}
	return qfalse;
}

static qboolean AI_RocketPlan( gentity_t *self, gentity_t *enemy, aiOrdnancePlan_t *plan )
{
	vec3_t target, mins = {-3,-3,-3}, maxs = {3,3,3};
	float distance, travel;
	trace_t tr;
	int radius = G_BackpackRocketSplashRadius(self);
	if ( self->client->skillLevel[SK_BACKPACKROCKET] < FORCE_LEVEL_1 ||
		self->client->backpackrocketTime > level.time || !radius ) return qfalse;
	AI_ThrowStart(self, plan->start); plan->start[2] += 15;
	distance = Distance(plan->start, enemy->r.currentOrigin);
	if ( distance < radius + 96.0f || distance > 2200 ) return qfalse;
	travel = distance / 2000.0f;
	VectorMA(enemy->r.currentOrigin, travel, enemy->client->ps.velocity, target);
	target[2] += enemy->client->ps.viewheight * 0.35f;
	trap_Trace(&tr, plan->start, mins, maxs, target, self->s.number, MASK_SHOT);
	if ( tr.startsolid || tr.allsolid || (tr.fraction < 1.0f && tr.entityNum != enemy->s.number) ) return qfalse;
	VectorCopy(tr.endpos, plan->impact);
	if ( !AI_BlastClear(self, plan->impact, radius, travel, qtrue) ) return qfalse;
	VectorSubtract(target, plan->start, plan->velocity);
	if ( VectorNormalize(plan->velocity) == 0 ) return qfalse;
	vectoangles(plan->velocity, plan->angles);
	plan->weapon = WP_ROCKET_LAUNCHER;
	plan->flightTime = travel;
	return qtrue;
}

static qboolean AI_Plan( gentity_t *self, gentity_t *enemy, aiOrdnancePlan_t *plan )
{
	static const int preference[] = { WP_THERMAL, WP_TRIP_MINE, WP_DET_PACK };
	int i;
	if ( !AI_Enemy(self, enemy) || !AI_VisibleEnemy(self, enemy) ) return qfalse;
	for ( i = 0; i < 3; ++i ) if ( AI_ThrowPlan(self, enemy, preference[i], plan) ) return qtrue;
	return AI_RocketPlan(self, enemy, plan);
}

static qboolean AI_Aim( gentity_t *self, usercmd_t *cmd, const vec3_t desired, int elapsed )
{
	float originalYaw, newYaw, radians, f, r, scale, maximum;
	vec3_t angles;
	int i;
	qboolean aligned = qtrue;
	maximum = 240.0f * elapsed / 1000.0f;
	originalYaw = SHORT2ANGLE(cmd->angles[YAW] + self->client->ps.delta_angles[YAW]);
	VectorCopy(self->client->ps.viewangles, angles);
	for ( i = PITCH; i <= YAW; ++i ) {
		float difference = AngleSubtract(desired[i], angles[i]);
		if ( difference > maximum ) difference = maximum;
		if ( difference < -maximum ) difference = -maximum;
		angles[i] += difference;
		if ( fabs(AngleSubtract(desired[i], angles[i])) > 3.0f ) aligned = qfalse;
		cmd->angles[i] = ANGLE2SHORT(angles[i]) - self->client->ps.delta_angles[i];
	}
	newYaw = angles[YAW];
	radians = (newYaw - originalYaw) * (M_PI / 180.0f);
	f = cmd->forwardmove * cos(radians) - cmd->rightmove * sin(radians);
	r = cmd->forwardmove * sin(radians) + cmd->rightmove * cos(radians);
	scale = fmax(fabs(f), fabs(r));
	if ( scale > 127 ) { f *= 127.0f / scale; r *= 127.0f / scale; }
	cmd->forwardmove = (signed char)f;
	cmd->rightmove = (signed char)r;
	return aligned;
}

qboolean G_AIOrdnanceUpdate( gentity_t *self, gentity_t *enemy, usercmd_t *cmd )
{
	aiOrdnanceState_t *state;
	aiOrdnancePlan_t plan;
	int now = level.time, elapsed, generation, spawnCount, lockDelay;
	gclient_t *launchClient;
	qboolean launched, aligned;
	if ( !self || !self->client || !cmd || self->s.number < 0 || self->s.number >= ENTITYNUM_WORLD ) return qfalse;
	state = &aiOrdnance[self->s.number];
	spawnCount = self->client->ps.persistant[PERS_SPAWN_COUNT];
	if ( state->client != self->client || state->generation != self->s.userInt2 ||
		state->spawnCount != spawnCount || now < state->lastTime ) {
		memset(state, 0, sizeof(*state));
		state->client = self->client; state->generation = self->s.userInt2; state->spawnCount = spawnCount;
		state->lastAimTime = now - 50;
		state->enemyNum = ENTITYNUM_NONE;
	}
	state->lastTime = now;
	if ( !AI_Autonomous(self) ) { AI_Cancel(state); return qfalse; }
	/* Equipped throwables must use this same skill/preference/safety policy.
	 * This includes losing the enemy: clearing buttons alone releases a charge.
	 * Script/manual callers use Cancel instead, retaining their authored input. */
	if ( AI_WeaponSkill(self->client->ps.weapon) >= 0 ) {
		cmd->buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK);
		if ( self->client->ps.weaponstate == WEAPON_CHARGING || self->client->ps.weaponstate == WEAPON_CHARGING_ALT ) {
			self->client->ps.weaponstate = WEAPON_READY;
			self->client->ps.weaponChargeTime = 0;
		}
		if ( self->NPC ) self->NPC->attackHoldTime = 0;
	}
	if ( !AI_Enemy(self, enemy) ) { AI_Cancel(state); return qfalse; }
	if ( state->weapon != WP_NONE && (state->enemyNum != enemy->s.number || state->enemyGeneration != enemy->s.userInt2) ) AI_Cancel(state);
	if ( state->weapon == WP_NONE && (now < state->nextDecision || now < state->nextAttack) ) return qfalse;
	if ( self->client->ps.weaponstate == WEAPON_CHARGING || self->client->ps.weaponstate == WEAPON_CHARGING_ALT ) return qfalse;
	if ( state->weapon == WP_NONE ) {
		state->nextDecision = now + AI_ORDNANCE_DECISION_MS + (self->s.number % 5) * 25;
		if ( !AI_Plan(self, enemy, &plan) ) return qfalse;
		state->weapon = plan.weapon; state->reservedAt = now;
		state->alignedAt = 0; state->enemyNum = enemy->s.number; state->enemyGeneration = enemy->s.userInt2;
		state->plan = plan; state->nextPlan = now + 150;
	} else {
		if ( now - state->reservedAt > AI_ORDNANCE_BUSY_MS ) {
			AI_Cancel(state); state->nextDecision = now + AI_ORDNANCE_RETRY_MS; return qfalse;
		}
		/* Do not repeat a multi-segment arc and blast query at every 50ms NPC
		 * movement tick. The launch below always receives a fresh safety check. */
		if ( now >= state->nextPlan ) {
			if ( !AI_Plan(self, enemy, &plan) ) {
				AI_Cancel(state); state->nextDecision = now + AI_ORDNANCE_RETRY_MS; return qfalse;
			}
			if ( plan.weapon != state->weapon ) { state->weapon = plan.weapon; state->alignedAt = 0; }
			state->plan = plan; state->nextPlan = now + 150;
		}
		plan = state->plan;
	}
	cmd->buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK);
	if ( self->NPC ) self->NPC->attackHoldTime = 0;
	elapsed = now - state->lastAimTime;
	if ( elapsed < 0 ) elapsed = 0;
	if ( elapsed > 100 ) elapsed = 100;
	state->lastAimTime = now;
	aligned = AI_Aim(self, cmd, plan.angles, elapsed);
	if ( !aligned ) { state->alignedAt = 0; return qtrue; }
	if ( !state->alignedAt ) state->alignedAt = now;
	lockDelay = plan.weapon == WP_ROCKET_LAUNCHER && self->client->skillLevel[SK_BACKPACKROCKET] >= FORCE_LEVEL_2 ?
		(g_gametype.integer == GT_SIEGE ? 1500 : 750) : 150;
	if ( now - state->alignedAt < lockDelay || self->client->ps.weaponTime > 0 ) return qtrue;
	{
		aiOrdnancePlan_t fresh;
		if ( !AI_Plan(self, enemy, &fresh) ) {
			AI_Cancel(state); state->nextDecision = now + AI_ORDNANCE_RETRY_MS; return qtrue;
		}
		if ( fresh.weapon != plan.weapon || fabs(AngleSubtract(fresh.angles[PITCH], plan.angles[PITCH])) > 3.0f ||
			fabs(AngleSubtract(fresh.angles[YAW], plan.angles[YAW])) > 3.0f ) {
			state->weapon = fresh.weapon; state->plan = fresh; state->nextPlan = now + 150;
			state->alignedAt = 0; return qtrue;
		}
		plan = fresh;
	}
	generation = self->s.userInt2; launchClient = self->client;
	if ( plan.weapon == WP_ROCKET_LAUNCHER )
		launched = G_FireBackpackRocket(self, plan.start, plan.velocity,
			self->client->skillLevel[SK_BACKPACKROCKET] >= FORCE_LEVEL_2 ? enemy : NULL, qtrue);
	else launched = G_AIThrowExplosive(self, plan.weapon, plan.start, plan.velocity);
	if ( !self->inuse || self->s.userInt2 != generation || self->client != launchClient ) return qfalse;
	AI_Cancel(state);
	state->nextDecision = now + AI_ORDNANCE_RETRY_MS;
	if ( launched ) state->nextAttack = now + AI_ORDNANCE_THROW_MS;
	return qtrue;
}

static gentity_t *AI_DeployableOwner( gentity_t *ent )
{
	gentity_t *owner;
	if ( ent->r.ownerNum < 0 || ent->r.ownerNum >= ENTITYNUM_WORLD ) return NULL;
	owner = &g_entities[ent->r.ownerNum];
	if ( !AI_LiveActor(owner) || owner->s.userInt2 != ent->genericValue6 ||
		owner->client->ps.persistant[PERS_SPAWN_COUNT] != ent->genericValue7 ) return NULL;
	return owner;
}

static void AI_ReleaseDetPack( gentity_t *ent )
{
	gentity_t *owner, *other = NULL;
	if ( ent->s.weapon != WP_DET_PACK || ent->r.ownerNum < 0 || ent->r.ownerNum >= ENTITYNUM_WORLD ) return;
	owner = &g_entities[ent->r.ownerNum];
	if ( !owner->inuse || !owner->client || owner->s.userInt2 != ent->genericValue6 ||
		owner->client->ps.persistant[PERS_SPAWN_COUNT] != ent->genericValue7 ) return;
	while ( (other = G_Find(other, FOFS(classname), "detpack")) != NULL ) {
		if ( other != ent && other->parent == owner && other->think != G_FreeEntity && other->think != DetPackBlow ) return;
	}
	owner->client->ps.hasDetPackPlanted = qfalse;
}

void G_AIDeployableThink( gentity_t *ent )
{
	gentity_t *owner = AI_DeployableOwner(ent), *enemy = NULL;
	int generation = ent->s.userInt2, i, count, *entities;
	vec3_t mins, maxs;
	const int bytes = OBP_MAX_SPATIAL_QUERY_ENTITIES * sizeof(int);
	if ( !owner || level.time >= ent->genericValue8 ) { AI_ReleaseDetPack(ent); G_FreeEntity(ent); return; }
	if ( ent->s.pos.trType != TR_STATIONARY ) {
		/* Planting intentionally disables contact. G_Throw/G_StartObjectMoving
		 * can restart that same controller, including a restored planted save.
		 * Re-enter moving contact and detach from the surface we have left. */
		if ( !ent->touch ) {
			ent->touch = G_AIDeployableTouch;
			ent->target_ent = NULL;
			ent->genericValue12 = 0;
			ent->s.groundEntityNum = ENTITYNUM_NONE;
		}
		G_RunObject(ent);
		if ( !ent->inuse || ent->s.userInt2 != generation || ent->think != G_AIDeployableThink ) return;
	}
	ent->nextthink = level.time + (ent->s.pos.trType == TR_STATIONARY ? 300 : FRAMETIME);
	if ( level.time < ent->genericValue9 || level.time < ent->genericValue10 ) return;
	ent->genericValue10 = level.time + 300;
	for ( i = 0; i < 3; ++i ) { mins[i] = ent->r.currentOrigin[i] - 256; maxs[i] = ent->r.currentOrigin[i] + 256; }
	entities = (int *)BG_TempAlloc(bytes);
	if ( !entities ) return;
	count = trap_EntitiesInBox(mins, maxs, entities, OBP_MAX_SPATIAL_QUERY_ENTITIES);
	for ( i = 0; i < count && count < OBP_MAX_SPATIAL_QUERY_ENTITIES; ++i ) {
		int n = entities[i];
		trace_t tr;
		if ( n < 0 || n >= ENTITYNUM_WORLD || !AI_Enemy(owner, &g_entities[n]) ||
			DistanceSquared(ent->r.currentOrigin, g_entities[n].r.currentOrigin) > 256.0f * 256.0f ) continue;
		trap_Trace(&tr, ent->r.currentOrigin, NULL, NULL, g_entities[n].r.currentOrigin, ent->s.number, MASK_SHOT);
		if ( !tr.startsolid && !tr.allsolid && (tr.fraction == 1.0f || tr.entityNum == n) ) { enemy = &g_entities[n]; break; }
	}
	BG_TempFree(bytes);
	if ( !enemy || !AI_Autonomous(owner) || !AI_BlastClear(owner, ent->r.currentOrigin, ent->splashRadius, 0, qtrue) ) return;
	if ( ent->s.weapon == WP_TRIP_MINE ) laserTrapExplode(ent);
	else {
		if ( ent->target_ent && (!ent->target_ent->inuse || ent->target_ent->s.userInt2 != ent->genericValue12) ) ent->target_ent = NULL;
		AI_ReleaseDetPack(ent);
		DetPackBlow(ent);
	}
}

void G_AIDeployableTouch( gentity_t *ent, gentity_t *other, trace_t *trace )
{
	int generation = ent->s.userInt2;
	if ( other && other->client ) {
		/* Do not turn a short placement throw into an immediate suicide blast.
		 * Deflect from actors and let the deployed device choose a safe fuse. */
		G_BounceObject(ent, trace);
		return;
	}
	if ( ent->s.weapon == WP_TRIP_MINE ) laserTrapStick(ent, trace->endpos, trace->plane.normal);
	else {
		/* Non-world moving objects can explode native detpacks immediately.
		 * Keep these tactical throws on ordinary static collision surfaces. */
		if ( other && other->s.number < ENTITYNUM_WORLD && !(other->flags & FL_BBRUSH) ) {
			G_BounceObject(ent, trace); return;
		}
		charge_stick(ent, other, trace);
	}
	if ( !ent->inuse || ent->s.userInt2 != generation ) return;
	ent->genericValue12 = ent->target_ent ? ent->target_ent->s.userInt2 : 0;
	ent->touch = NULL;
	ent->s.pos.trType = TR_STATIONARY;
	VectorClear(ent->s.pos.trDelta);
	ent->think = G_AIDeployableThink;
	ent->nextthink = level.time + 100;
	if ( ent->genericValue9 < level.time + 1000 ) ent->genericValue9 = level.time + 1000;
}

void G_AIConfigureDeployable( gentity_t *projectile, gentity_t *owner )
{
	/* This think owns object movement and retirement. Sending a native pack
	 * through G_RunItem as well would run a second collision pass around it. */
	projectile->physicsObject = qfalse;
	projectile->genericValue6 = owner->s.userInt2;
	projectile->genericValue7 = owner->client->ps.persistant[PERS_SPAWN_COUNT];
	projectile->genericValue8 = level.time + AI_DEPLOYABLE_LIFETIME;
	projectile->genericValue9 = level.time + 2000;
	projectile->genericValue10 = level.time;
	projectile->think = G_AIDeployableThink;
	projectile->touch = G_AIDeployableTouch;
	projectile->nextthink = level.time + FRAMETIME;
}

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_g_ai_ordnance
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_g_ai_ordnance
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */

//[SPPortComplete]
#include "b_local.h"
#include "g_nav.h"
#include "anims.h"
#include "w_saber.h"

extern void Boba_FireDecide( void );
extern qboolean Boba_Flying( gentity_t *self );
extern void Boba_FlyStart( gentity_t *self );
extern void Boba_FlyStop( gentity_t *self );
extern gentity_t *FindClosestPlayer( vec3_t position, int enemyTeam );
extern qboolean G_ValidEnemy( gentity_t *self, gentity_t *enemy );
extern float G_GroundDistance( gentity_t *self );

/* Orbiting is a combat move, not a way through a doorway. Check the actual
 * body clearance at our flight height before selecting it. Body collisions
 * belong to normal NPC avoidance, so another actor does not force a landing. */
static qboolean Boba_FlightPathBlocked( gentity_t *goal, qboolean scriptedMove )
{
	trace_t tr;
	vec3_t end, mins;
	int mask = (NPC->clipmask & ~CONTENTS_BODY) | CONTENTS_BOTCLIP;

	VectorCopy( NPC->r.mins, mins );
	mins[2] += STEPSIZE;
	if ( !Boba_Flying( NPC ) )
	{
		VectorCopy( NPC->r.currentOrigin, end );
		end[2] += 96.0f;
		trap_Trace( &tr, NPC->r.currentOrigin, mins, NPC->r.maxs,
			end, NPC->s.number, mask );
		if ( tr.startsolid || tr.allsolid || tr.fraction < 1.0f )
		{
			return qtrue;
		}
	}

	VectorCopy( goal->r.currentOrigin, end );
	if ( !scriptedMove ) end[2] += 96.0f;
	trap_Trace( &tr, NPC->r.currentOrigin, mins, NPC->r.maxs,
		end, NPC->s.number, mask );
	if ( !scriptedMove && !tr.startsolid && !tr.allsolid && tr.fraction < 1.0f &&
		end[2] < NPC->r.currentOrigin[2] && tr.plane.normal[2] >= 0.7f &&
		!(tr.contents & (CONTENTS_BOTCLIP | CONTENTS_LAVA | CONTENTS_SLIME)) )
	{
		/* A descending pursuit trace can hit the platform we are standing
		 * over before it reaches a lower enemy. That is not a doorway: landing
		 * here repeatedly renews bobaGroundRoute and prevents the takeoff
		 * needed to leave the ledge. Keep powered pursuit when the horizontal
		 * hull sweep is clear; Pmove still enforces the floor and every wall.
		 * Authored navigation keeps its original route and landing policy. */
		end[2] = NPC->r.currentOrigin[2];
		trap_Trace( &tr, NPC->r.currentOrigin, mins, NPC->r.maxs,
			end, NPC->s.number, mask );
	}
	return (qboolean)(tr.startsolid || tr.allsolid || tr.fraction < 1.0f);
}

/* Never turn off the pack over a shaft merely because a door/wall is ahead.
 * Land only on nearby walkable support; otherwise retain powered navigation. */
static qboolean Boba_HasLandingFloor( void )
{
	trace_t tr;
	vec3_t end;

	VectorCopy( NPC->r.currentOrigin, end );
	end[2] -= 128.0f;
	trap_Trace( &tr, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs,
		end, NPC->s.number, (NPC->clipmask & ~CONTENTS_BODY) |
		CONTENTS_BOTCLIP | CONTENTS_LAVA | CONTENTS_SLIME );
	return (qboolean)(!tr.startsolid && !tr.allsolid && tr.fraction < 1.0f &&
		tr.plane.normal[2] >= 0.7f && /* Same walkable slope as Pmove. */
		!(tr.contents & (CONTENTS_BOTCLIP | CONTENTS_LAVA | CONTENTS_SLIME)));
}

static qboolean Boba_FollowBlockedRoute( void )
{
	qboolean scriptedMove, needsRoute, moving;
	gentity_t *goal;

	scriptedMove = trap_ICARUS_TaskIDPending( NPC, TID_MOVE_NAV );
	goal = scriptedMove ? NPCInfo->goalEntity : NPC->enemy;
	if ( !goal )
	{
		return qfalse;
	}
	needsRoute = Boba_FlightPathBlocked( goal, scriptedMove );
	if ( !needsRoute && !scriptedMove && TIMER_Done( NPC, "bobaGroundRoute" ) )
	{
		return qfalse;
	}
	if ( needsRoute )
	{
		/* Keep weapon/takeoff decisions from immediately undoing the landing.
		 * Brief hysteresis lets the whole hull leave the door frame. */
		TIMER_Set( NPC, "bobaGroundRoute", 500 );
	}
	if ( needsRoute && Boba_Flying( NPC ) && Boba_HasLandingFloor() )
	{
		Boba_FlyStop( NPC );
		if ( NPC->client->ps.pm_type == PM_JETPACK )
		{
			NPC->client->ps.pm_type = PM_NORMAL;
		}
		if ( NPC->client->ps.velocity[2] > 0.0f )
		{
			NPC->client->ps.velocity[2] = 0.0f;
		}
	}

	Boba_FireDecide();
	ucmd.forwardmove = ucmd.rightmove = ucmd.upmove = 0;
	VectorClear( NPC->client->ps.moveDir );
	if ( !scriptedMove )
	{
		if ( !(NPCInfo->scriptFlags & SCF_CHASE_ENEMIES) )
		{
			NPC_FaceEnemy( qtrue );
			NPC_UpdateAngles( qtrue, qtrue );
			return qtrue;
		}
		NPCInfo->goalEntity = NPC->enemy;
		NPCInfo->goalRadius = 32;
	}
	NPCInfo->combatMove = qtrue;
	moving = NPC_MoveToGoal( qtrue );
	if ( !moving )
	{
		/* No reachable route is not permission to push through a locked door. */
		ucmd.forwardmove = ucmd.rightmove = 0;
		VectorClear( NPC->client->ps.moveDir );
	}
	else if ( Boba_Flying( NPC ) )
	{
		vec3_t dir;
		AngleVectors( NPCInfo->lastPathAngles, dir, NULL, NULL );
		ucmd.upmove = (dir[2] > 0.1f) ? 127 : ((dir[2] < -0.1f) ? -127 : 0);
	}
	NPC_FaceEnemy( qtrue );
	NPC_UpdateAngles( qtrue, qtrue );
	return qtrue;
}

void NPC_BehaviorSet_BobaFett( int bState )
{
	// SP intent: Boba has a dedicated flight "mode" and should keep hunting/orbiting while in the air.
	// MP reality: we must drive that via ucmd after weapon logic so movement isn't stomped.

	if ( !NPC || !NPC->client || !NPCInfo )
	{
		return;
	}

	// Aggressive enemy reacquire (RocketTrooper-style). Avoid "hover idle" when enemy pointer drops.
	if ( NPC->enemy && !G_ValidEnemy( NPC, NPC->enemy ) )
	{
		G_ClearEnemy( NPC );
	}

	if ( !NPC->enemy )
	{
		NPC_CheckEnemyExt( qtrue );
		if ( !NPC->enemy )
		{
			gentity_t *closestPlayer = FindClosestPlayer( NPC->r.currentOrigin, NPC->client->enemyTeam );
			if ( closestPlayer && G_ValidEnemy( NPC, closestPlayer ) )
			{
				NPC->enemy = closestPlayer;
			}
		}
	}

	if ( Boba_FollowBlockedRoute() )
	{
		G_CheckCharmed( NPC );
		return;
	}

	// If we're not flying, use normal humanoid ground behavior.
	if ( !Boba_Flying( NPC ) )
	{
		NPC_BSST_Default();

		if ( NPC->enemy )
		{
			vec3_t flat;
			VectorSubtract( NPC->enemy->r.currentOrigin, NPC->r.currentOrigin, flat );
			flat[2] = 0.0f;
			const float distSq2D = VectorLengthSquared( flat );

			// SP-like: take off once engaged unless point-blank. Debounced.
			// In SP, Boba will also jet to reposition even at relatively short range.
			if ( TIMER_Done( NPC, "takeoffDebounce" )
				&& ( distSq2D > ( 32.0f * 32.0f ) || Q_irand( 0, 3 ) == 0 ) )
			{
				Boba_FlyStart( NPC );
				TIMER_Set( NPC, "takeoffDebounce", Q_irand( 2000, 3500 ) );
			}

			Boba_FireDecide();
		}
		G_CheckCharmed( NPC );
		return;
	}

	// --- Flying behavior ---
	if ( NPC->enemy )
	{
		Boba_FireDecide();
	}

	// Apply jetpack steering LAST (RocketTrooper pattern) so we don't hover-stall.
	{
		vec3_t toEnemy, flat;
		float distSq2D = 0.0f;
		float desiredZ = NPC->r.currentOrigin[2];

		if ( NPC->enemy )
		{
			VectorSubtract( NPC->enemy->r.currentOrigin, NPC->r.currentOrigin, toEnemy );
			VectorCopy( toEnemy, flat );
			flat[2] = 0.0f;
			distSq2D = VectorLengthSquared( flat );

			NPC_FaceEnemy( qtrue );
			NPC_UpdateAngles( qtrue, qtrue );

			// Hover around enemy height (SP-like), with a small per-NPC wobble.
			desiredZ = NPC->enemy->r.currentOrigin[2] + 96.0f + ( ( (NPC->s.number + (level.time / 1000)) & 1 ) ? 24.0f : -24.0f );
		}
		else
		{
			// No enemy: land after a short grace period (don't hover frozen).
			const int t = TIMER_Get( NPC, "bobaNoEnemyLand" );
			if ( t == -1 )
			{
				TIMER_Set( NPC, "bobaNoEnemyLand", 1200 );
			}
			else if ( t < level.time )
			{
				TIMER_Remove( NPC, "bobaNoEnemyLand" );
				Boba_FlyStop( NPC );
			}
			ucmd.forwardmove = 0;
			ucmd.rightmove = 0;
			ucmd.upmove = 0;
			G_CheckCharmed( NPC );
			return;
		}

		// Cap altitude above ground to avoid flying off into the sky.
		{
			extern float G_GroundDistance( gentity_t *self );
			const float groundDist = G_GroundDistance( NPC );
			if ( groundDist > 520.0f )
			{
				ucmd.upmove = -127;
			}
			else
			{
				const float dz = desiredZ - NPC->r.currentOrigin[2];
				if ( dz > 24.0f )
					ucmd.upmove = 127;
				else if ( dz < -24.0f )
					ucmd.upmove = -127;
				else
					ucmd.upmove = 0;
			}
		}

		/* SP Boba advances outside roughly 200 units. Stay near that range
		 * instead of spending most of the pursuit circling at full strafe. */
		{
			float nearDist = 160.0f, farDist = 224.0f;
			int strafe = 64;
			if ( (NPC->enemy->s.weapon == WP_SABER &&
				 (!NPC->enemy->client || NPC->enemy->client->ps.saberHolstered != 2)) ||
				NPC->enemy->s.weapon == WP_MELEE || NPC->enemy->s.weapon == WP_STUN_BATON )
			{
				/* Leave extra room for a currently equipped close-combat weapon. */
				nearDist = 176.0f;
				farDist = 224.0f;
			}
			if ( NPC->client->ps.weapon == WP_ROCKET_LAUNCHER &&
				(Boba_CloseRangeWeapon( NPC ) == WP_NONE ||
				 (NPCInfo->scriptFlags & (SCF_FIRE_WEAPON | SCF_FIRE_WEAPON_NO_ANIM))) )
			{
				nearDist = BOBA_ROCKET_SAFE_DISTANCE;
				farDist = nearDist + 64.0f;
			}
			if ( !(NPCInfo->scriptFlags & SCF_CHASE_ENEMIES) )
			{
				ucmd.forwardmove = ucmd.rightmove = ucmd.upmove = 0;
				VectorClear( NPC->client->ps.moveDir );
			}
			else
			{
				if ( distSq2D > farDist * farDist )
				{
					ucmd.forwardmove = 127;
					strafe = 32;
				}
				else if ( distSq2D < nearDist * nearDist )
				{
					ucmd.forwardmove = -64;
				}
				else
				{
					ucmd.forwardmove = 0;
				}
				ucmd.rightmove = ( ((level.time / 600) + NPC->s.number) & 1 ) ? strafe : -strafe;
			}
		}

		// Add mild ranged pressure like SP Boba: if we have bowcaster and target is visible, shoot in bursts.
		if ( NPC->enemy
			&& !(NPCInfo->scriptFlags & (SCF_DONT_FIRE | SCF_FIRE_WEAPON | SCF_FIRE_WEAPON_NO_ANIM))
			&& !(NPC->enemy->flags & FL_DONT_SHOOT)
			&& (NPC->client->ps.stats[STAT_WEAPONS] & (1 << WP_BOWCASTER))
			&& NPC->client->ps.weapon == WP_BOWCASTER
			&& NPC_ClearLOS4( NPC->enemy )
			&& !(NPCInfo->aiFlags & NPCAI_FLAMETHROW) )
		{
			if ( ((level.time / 250) & 1) == 0 )
			{
				ucmd.buttons |= BUTTON_ATTACK;
			}
		}
	}

	G_CheckCharmed( NPC );
}

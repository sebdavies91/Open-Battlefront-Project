//[NPCSandCreature]
// leave this line at the top of all AI_xxxx.cpp files for PCH reasons...
#include "g_headers.h"
   
#include "b_local.h"
#include "g_campaign.h"

extern void G_Knockdown( gentity_t *self, gentity_t *attacker, const vec3_t pushDir, float strength, qboolean breakSaberLock );
extern void G_SoundOnEnt(gentity_t *ent, int channel, const char *soundPath);
extern float Q_flrand(float min, float max);
extern void G_GetBoltPosition(gentity_t *self, int boltIndex, vec3_t pos, int modelIndix);
extern void Rancor_DropVictim( gentity_t *self );//wahoo - :p
extern void ClearNPCGlobals( void );

#define MIN_ATTACK_DIST_SQ	128
#define MIN_MISS_DIST		100
#define MIN_MISS_DIST_SQ	(MIN_MISS_DIST*MIN_MISS_DIST)
#define MAX_MISS_DIST		500
#define MAX_MISS_DIST_SQ	(MAX_MISS_DIST*MAX_MISS_DIST)
#define MIN_SCORE			-37500 //speed of (50*50) - dist of (200*200)

/* Sand-creature-owned, serialized hold snapshot (no entity-layout change):
 * genericValue11 = victim generation, 12 = contents, 13 = clipmask,
 * 14 = client spawn count, 15 = victim number + 1 (negative while completing).
 * These fields are unused by the shared NPC/script code for this class. */
static void SandCreature_ClearHold( gentity_t *self )
{
	self->genericValue11 = self->genericValue12 = self->genericValue13 = 0;
	self->genericValue14 = self->genericValue15 = 0;
}

static gentity_t *SandCreature_HeldVictim( gentity_t *self )
{
	int number = self->genericValue15;
	gentity_t *victim;
	if (number < 0) number = -number;
	if (number <= 0 || number > MAX_GENTITIES) return NULL;
	victim = &g_entities[number - 1];
	if (!victim->inuse || victim->s.userInt2 != self->genericValue11 ||
		self->activator != victim || victim->activator != self) return NULL;
	if (victim->client)
	{
		if (victim->client->ps.persistant[PERS_SPAWN_COUNT] != self->genericValue14 ||
			!(victim->client->ps.eFlags2 & EF2_HELD_BY_MONSTER)) return NULL;
	}
	else if (!(victim->s.eFlags2 & EF2_HELD_BY_MONSTER)) return NULL;
	return victim;
}

static qboolean SandCreature_CanConsume( gentity_t *self, gentity_t *victim, qboolean held )
{
	if (!self || !self->inuse || self->health <= 0 || !self->client ||
		self->client->ps.duelInProgress || !victim || !victim->inuse || victim == self)
		return qfalse;
	if (!victim->client)
		return victim->s.eType == ET_MISSILE && victim->s.weapon == WP_THERMAL &&
			(held || !(victim->s.eFlags2 & EF2_HELD_BY_MONSTER));
	if (victim->health <= 0 || !victim->takedamage ||
		(victim->flags & (FL_GODMODE | FL_UNDYING | FL_DONT_SHOOT |
		 FL_DMG_BY_SABER_ONLY | FL_DMG_BY_HEAVY_WEAP_ONLY)) ||
		victim->damageRedirect || victim->client->noclip || victim->m_pVehicle ||
		victim->client->ps.m_iVehicleNum || victim->client->NPC_class == CLASS_VEHICLE ||
		victim->client->ps.duelInProgress || G_IsSpecialCharacterPilot(victim) ||
		(!victim->NPC && victim->client->sess.sessionTeam == TEAM_SPECTATOR) ||
		(!held && (victim->client->ps.eFlags2 & EF2_HELD_BY_MONSTER))) return qfalse;
	return qtrue;
}

/* Also used by the sand creature's death path. A protected or interrupted
 * live victim regains its original collision, instead of escaping as a ghost.
 * A reused entity slot must never receive the old victim's release state. */
void SandCreature_ReleaseVictim( gentity_t *self )
{
	gentity_t *victim;
	gclient_t *victimClient;
	int generation, spawnCount, contents, clipmask;
	if (!self) return;
	victim = SandCreature_HeldVictim(self);
	contents = self->genericValue12;
	clipmask = self->genericValue13;
	SandCreature_ClearHold(self);
	if (victim)
	{
		victimClient = victim->client;
		generation = victim->s.userInt2;
		spawnCount = victimClient ? victimClient->ps.persistant[PERS_SPAWN_COUNT] : 0;
		Rancor_DropVictim(self);
		if (victim->inuse && victim->client == victimClient &&
			victim->s.userInt2 == generation && victim->activator == self &&
			(!victimClient || victimClient->ps.persistant[PERS_SPAWN_COUNT] == spawnCount))
		{
			victim->activator = NULL;
			victim->s.eFlags2 &= ~EF2_HELD_BY_MONSTER;
			if (victim->health > 0 || !victimClient)
			{
				victim->r.contents = contents;
				victim->clipmask = clipmask;
				trap_LinkEntity(victim);
			}
		}
	}
	self->activator = self->enemy = NULL;
	if (self->NPC) self->NPC->goalEntity = NULL;
	if (self->client) self->client->ps.eFlags2 &= ~EF2_GENERIC_NPC_FLAG;
}

/* G_Damage runs authored death callbacks. Preserve this actor's identity and
 * command across nested AI, and stop if a callback removes/replaces it. */
static qboolean SandCreature_FinishVictim( void )
{
	gentity_t *self = NPC;
	gentity_t *victim = SandCreature_HeldVictim(self);
	gclient_t *victimClient = victim ? victim->client : NULL;
	const int victimGeneration = victim ? victim->s.userInt2 : 0;
	const int victimSpawn = victimClient ? victimClient->ps.persistant[PERS_SPAWN_COUNT] : 0;
	gclient_t *selfClient = self->client;
	gNPC_t *selfInfo = self->NPC;
	const int generation = self->s.userInt2;
	const int marker = self->genericValue15;
	usercmd_t command = ucmd;
	if (!victim || !SandCreature_CanConsume(self, victim, qtrue))
	{
		SandCreature_ReleaseVictim(self);
		return qtrue;
	}
	/* Mutual ownership remains intact for the validated damage path. The
	 * negative marker prevents reentrant behavior from completing it twice. */
	self->genericValue15 = -marker;
	if (victim->client)
		G_Damage(victim, self, self, NULL, victim->r.currentOrigin, 1,
			DAMAGE_SAND_SWALLOW, MOD_MELEE);
	else
		G_Damage(victim, self, self, NULL, victim->r.currentOrigin,
			victim->health > 0 ? victim->health : 1,
			DAMAGE_NO_PROTECTION | DAMAGE_NO_KNOCKBACK, MOD_MELEE);
	if (!self->inuse || self->client != selfClient || self->NPC != selfInfo ||
		self->s.userInt2 != generation || self->health <= 0)
	{
		ClearNPCGlobals();
		return qfalse;
	}
	NPC = self;
	NPCInfo = selfInfo;
	client = selfClient;
	ucmd = command;
	/* A death script may explicitly release the old hold or begin a new one. */
	if (self->genericValue15 == -marker && self->activator == victim)
	{
		self->genericValue15 = marker;
		if (!victim->inuse || victim->s.userInt2 != victimGeneration ||
			victim->client != victimClient || (victimClient &&
			victimClient->ps.persistant[PERS_SPAWN_COUNT] != victimSpawn))
		{
			/* Discard the old snapshot without editing a replacement body. */
			SandCreature_ClearHold(self);
			self->activator = self->enemy = selfInfo->goalEntity = NULL;
			selfClient->ps.eFlags2 &= ~EF2_GENERIC_NPC_FLAG;
		}
		else SandCreature_ReleaseVictim(self);
	}
	return qtrue;
}

void SandCreature_Precache( void )
{
	int i;
	G_EffectIndex( "env/sand_dive" );
	G_EffectIndex( "env/sand_spray" );
	G_EffectIndex( "env/sand_move" );
	G_EffectIndex( "env/sand_move_breach" );
	//G_EffectIndex( "env/sand_attack_breach" );
	for ( i = 1; i < 4; i++ )
	{
		G_SoundIndex( va( "sound/chars/sand_creature/voice%d.mp3", i ) );
	}
	G_SoundIndex( "sound/chars/sand_creature/slither.wav" );
}

void SandCreature_ClearTimers( gentity_t *ent )
{
	SandCreature_ClearHold(ent);
	TIMER_Set( ent, "speaking", -level.time );
	TIMER_Set( ent, "breaching", -level.time );
	TIMER_Set( ent, "breachDebounce", -level.time );
	TIMER_Set( ent, "pain", -level.time );
	TIMER_Set( ent, "attacking", -level.time );
	TIMER_Set( ent, "missDebounce", -level.time );
}

/* SP NUAM
void NPC_SandCreature_Die( gentity_t *self, gentity_t *inflictor, gentity_t *other, const vec3_t point, int damage, int mod,int hitLoc )
{
	//FIXME: somehow make him solid when he dies?
}
*/

void NPC_SandCreature_Pain( gentity_t *self, gentity_t *attacker, int damage )
//void NPC_SandCreature_Pain( gentity_t *self, gentity_t *inflictor, gentity_t *other, const vec3_t point, int damage, int mod,int hitLoc )
{
	int counter;
	if ( TIMER_Done( self, "pain" ) )
	{
		//float playerDist;
		vec3_t shakePos;
		//FIXME: effect and sound
		//FIXME: shootable during this anim?
		NPC_SetAnim(self, SETANIM_LEGS, Q_irand(BOTH_ATTACK1,BOTH_ATTACK2), SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|SETANIM_FLAG_RESTART);
		G_AddEvent( self, EV_PAIN, Q_irand( 0, 100 ) );
		TIMER_Set( self, "pain", self->client->ps.legsTimer + Q_irand( 500, 2000 ) );
		//wahoo fix for el camera shake effect
		G_GetBoltPosition( self, self->client->renderInfo.headBolt, shakePos, 0 );
		for(counter = 0; counter < level.maxclients; counter++)
		{
			float playerDist;
			gentity_t *radiusEnt = &g_entities[counter];
			if(radiusEnt && radiusEnt->inuse && radiusEnt->client)
			{
				playerDist = Distance( radiusEnt->r.currentOrigin, self->r.currentOrigin );
				if ( playerDist < 256 )
					G_ScreenShake( shakePos, radiusEnt, 2.0f, 1000, qfalse );
			}
		}
	}
	self->enemy = self->NPC->goalEntity = NULL;
}

void SandCreature_MoveEffect( void )
{
	vec3_t	up = {0,0,1};
	vec3_t shakePos;
	vec3_t	org;
	int i;
	org[0] = NPC->r.currentOrigin[0];
	org[1] = NPC->r.currentOrigin[1];
	org[2] = NPC->r.absmin[2]+2;

	//float playerDist = Distance( /*wahoo change*/NPC->enemy->r.currentOrigin, NPC->r.currentOrigin );
	//if ( playerDist < 256 )
	//{
		//CGCam_Shake( 0.75f*playerDist/256.0f, 250 );
		G_GetBoltPosition( NPC, NPC->client->renderInfo.headBolt, shakePos, 0 );
	//}
	for(i = 0; i < level.maxclients; i++)
	{
		float playerDist;
		gentity_t *radiusEnt = &g_entities[i];
		if(radiusEnt && radiusEnt->inuse && radiusEnt->client)
		{
			playerDist = Distance( radiusEnt->r.currentOrigin, NPC->r.currentOrigin );
			if ( playerDist < 256 )
				G_ScreenShake( shakePos, radiusEnt, 2.0f, 250, qfalse );
		}
	}

	
	if ( level.time-NPC->client->ps.legsTimer > 2000 )
	{//first time moving for at least 2 seconds
		//clear speakingtime
		TIMER_Set( NPC, "speaking", -level.time );
	}

	if ( TIMER_Done( NPC, "breaching" ) 
		&& TIMER_Done( NPC, "breachDebounce" )
		&& TIMER_Done( NPC, "pain" )
		&& TIMER_Done( NPC, "attacking" )
		&& !Q_irand( 0, 10 ) )
	{//Breach!
		//FIXME: only do this while moving forward?
		trace_t	trace;
		//make him solid here so he can be hit/gets blocked on stuff. Check clear first.
		trap_Trace( &trace, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs, NPC->r.currentOrigin, NPC->s.number, MASK_NPCSOLID );
		if ( !trace.allsolid && !trace.startsolid )
		{
			NPC->clipmask = MASK_NPCSOLID;//turn solid for a little bit
			NPC->r.contents = CONTENTS_BODY;
			//NPC->takedamage = qtrue;//can be shot?

			//FIXME: Breach sound?
			//FIXME: Breach effect?
			NPC_SetAnim(NPC, SETANIM_LEGS, BOTH_WALK2, SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|SETANIM_FLAG_RESTART);
			TIMER_Set( NPC, "breaching", NPC->client->ps.legsTimer );
			TIMER_Set( NPC, "breachDebounce", NPC->client->ps.legsTimer+Q_irand( 0, 10000 ) );
		}
	}
	if ( !TIMER_Done( NPC, "breaching" ) )
	{//different effect when breaching
		//FIXME: make effect
		/*wahoo change to effect id*/G_PlayEffectID( G_EffectIndex( "env/sand_move_breach" ), org, up );
	}
	else
	{
		/*wahoo change to effect id*/G_PlayEffectID( G_EffectIndex( "env/sand_move" ), org, up );
	}
	NPC->s.loopSound = G_SoundIndex( "sound/chars/sand_creature/slither.wav" );
}

qboolean SandCreature_CheckAhead( vec3_t end )
{
	float	radius;
	float	dist;
	float	tFrac; 
	trace_t	trace;
	int clipmask = NPC->clipmask|CONTENTS_BOTCLIP;

	//make sure our goal isn't underground (else the trace will fail)
	vec3_t	bottom;
	bottom[0] = end[0];
	bottom[1] = end[1];
	bottom[2] = end[2]+NPC->r.mins[2];
	trap_Trace( &trace, end, vec3_origin, vec3_origin, bottom, NPC->s.number, NPC->clipmask );
	if ( trace.fraction < 1.0f )
	{//in the ground, raise it up
		end[2] -= NPC->r.mins[2]*(1.0f-trace.fraction)-0.125f;
	}

	trap_Trace( &trace, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs, end, NPC->s.number, clipmask );

	if ( trace.startsolid&&(trace.contents&CONTENTS_BOTCLIP) )
	{//started inside do not enter, so ignore them
		clipmask &= ~CONTENTS_BOTCLIP;
		trap_Trace( &trace, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs, end, NPC->s.number, clipmask );
	}
	//Do a simple check
	if ( ( trace.allsolid == qfalse ) && ( trace.startsolid == qfalse ) && ( trace.fraction == 1.0f ) )
		return qtrue;

	if ( !trace.startsolid && !trace.allsolid && trace.plane.normal[2] >= .7f )
	{
		return qtrue;
	}

	//This is a work around
	radius = ( NPC->r.maxs[0] > NPC->r.maxs[1] ) ? NPC->r.maxs[0] : NPC->r.maxs[1];
	dist = Distance( NPC->r.currentOrigin, end );
	if ( dist <= 0.125f ) return qfalse;
	tFrac = 1.0f - ( radius / dist );

	if ( !trace.startsolid && !trace.allsolid && trace.fraction >= tFrac )
		return qtrue;

	return qfalse;
}

qboolean SandCreature_Move( void )
{
	qboolean moved = qfalse;
	vec3_t dest, dir;
	float distance;
	if ( !NPCInfo->goalEntity || !NPCInfo->goalEntity->inuse )
	{
		VectorClear( NPC->client->ps.moveDir );
		ucmd.forwardmove = ucmd.rightmove = 0;
		return qfalse;
	}
	VectorCopy( NPCInfo->goalEntity->r.currentOrigin, dest );
	// Prefer a direct route over waypoints on open sand.
	if ( SandCreature_CheckAhead( dest ) )
	{
		VectorSubtract( dest, NPC->r.currentOrigin, dir );
		dir[2] = 0.0f; // terrain height is handled by pmove, not the chase heading
		distance = VectorNormalize( dir );
		if ( distance <= 0.125f )
		{
			NPCInfo->distToGoal = 0;
			NPC->client->ps.speed = 0;
			VectorClear( NPC->client->ps.moveDir );
			ucmd.forwardmove = ucmd.rightmove = 0;
			return qfalse;
		}
		VectorCopy( dir, NPC->client->ps.moveDir );
		NPCInfo->distToGoal = distance;
		vectoangles( dir, NPCInfo->lastPathAngles );
		NPCInfo->desiredPitch = 0.0f;
		NPCInfo->desiredYaw = AngleNormalize360( NPCInfo->lastPathAngles[YAW] );
		NPC->client->ps.speed = (ucmd.buttons & BUTTON_WALKING) ?
			NPCInfo->stats.walkSpeed : NPCInfo->stats.runSpeed;
		// ClientThink slows or stops NPCs until they face desiredYaw. Without
		// that heading update worms could never advance toward their target.
		ucmd.forwardmove = 127;
		ucmd.rightmove = 0;
		if (!trap_ICARUS_TaskIDPending(NPC, TID_MOVE_NAV))
		{
			/* Bound the closing speed at the behavior cadence. Full run input
			 * can cross the small grab window, reverse desiredYaw, and repeat
			 * while ClientThink brakes for the turn. Keep a closing allowance
			 * above a freshly heard prey's radial speed so runners remain
			 * catchable. Never read a silent/airborne target's new velocity. */
			float preySpeed = 0.0f;
			float maxSpeed = (float)((int)(NPCInfo->stats.runSpeed * 1.3f));
			float approachSpeed;
			if (maxSpeed < NPCInfo->stats.walkSpeed) maxSpeed = NPCInfo->stats.walkSpeed;
			if (NPC->enemy && NPC->enemy->inuse && NPC->enemy->client &&
				NPC->enemy->client->ps.groundEntityNum == ENTITYNUM_WORLD &&
				NPCInfo->enemyLastSeenTime == level.time &&
				VectorCompare(NPCInfo->enemyLastSeenLocation, NPC->enemy->r.currentOrigin))
				preySpeed = DotProduct(NPC->enemy->client->ps.velocity, dir);
			approachSpeed = preySpeed + 80.0f + distance / 0.25f;
			if (approachSpeed < 60.0f) approachSpeed = 60.0f;
			if (maxSpeed > approachSpeed)
				ucmd.forwardmove = (signed char)(127.0f * approachSpeed / maxSpeed);
		}
		moved = qtrue;
	}
	else
	{
		moved = NPC_MoveToGoal( qtrue );
	}
	if ( moved && NPC->radius )
	{
		vec3_t	newPos;
		float curTurfRange, newTurfRange;
		curTurfRange = DistanceHorizontal( NPC->r.currentOrigin, NPC->s.origin );
		VectorMA( NPC->r.currentOrigin, NPC->client->ps.speed/100.0f, NPC->client->ps.moveDir, newPos );
		newTurfRange = DistanceHorizontal( newPos, NPC->s.origin );
		if ( newTurfRange > NPC->radius && newTurfRange > curTurfRange )
		{//would leave our range
			//stop
			NPC->client->ps.speed = 0.0f;
			VectorClear( NPC->client->ps.moveDir );
			ucmd.forwardmove = ucmd.rightmove = 0;
			moved = qfalse;
		}
	}
	return (moved);
	//often erroneously returns false ???  something wrong with NAV...?
}

void SandCreature_Attack( qboolean miss )
{
	//float playerDist;
	vec3_t shakePos;
	int i;
	if (!NPC || !NPC->enemy || !NPC->enemy->inuse ||
		(!miss && (NPC->activator || !SandCreature_CanConsume(NPC, NPC->enemy, qfalse))))
		return;
	//FIXME: make it able to grab a thermal detonator, take it down, 
	//		then have it explode inside them, killing them 
	//		(or, do damage, making them stick half out of the ground and
	//		screech for a bit, giving you a chance to run for it!)

	//FIXME: effect and sound
	//FIXME: shootable during this anim?
	if ( !NPC->enemy->client )
	{
		NPC_SetAnim(NPC, SETANIM_LEGS, BOTH_ATTACK1, SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|SETANIM_FLAG_RESTART);
	}
	else
	{
		NPC_SetAnim(NPC, SETANIM_LEGS, Q_irand( BOTH_ATTACK1, BOTH_ATTACK2 ), SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|SETANIM_FLAG_RESTART);
	}
	//don't do anything else while in this anim
	TIMER_Set( NPC, "attacking", NPC->client->ps.legsTimer );
	//playerDist = Distance( /*wahoo change player->r.currentOrigin*/NPC->enemy->r.currentOrigin, NPC->r.currentOrigin );
	//if ( playerDist < 256 )
	//{
		//FIXME: tone this down
		//CGCam_Shake( 0.75f*playerDist/128.0f, NPC->client->ps.legsTimer );
		//CGCam_Shake( 1.0f*playerDist/128.0f, self->client->ps.legsTimer );
		//CGCam_Shake( 0.75f*playerDist/256.0f, 250 );
		G_GetBoltPosition( NPC, NPC->client->renderInfo.headBolt, shakePos, 0 );
		//G_ScreenShake( shakePos, NULL, 1.0f, NPC->client->ps.legsTimer, qfalse );

	for(i = 0; i < level.maxclients; i++)
	{
		float playerDist;
		gentity_t *radiusEnt = &g_entities[i];
		if(radiusEnt && radiusEnt->inuse && radiusEnt->client)
		{
			playerDist = Distance( radiusEnt->r.currentOrigin, NPC->r.currentOrigin );
			if ( playerDist < 256 )
				G_ScreenShake( shakePos, radiusEnt, 1.0f, NPC->client->ps.legsTimer, qfalse );
		}
	}


	//} 

	if ( miss )
	{//purposely missed him, chance of knocking him down
		//FIXME: if, during the attack anim, I do end up catching him close to my mouth, then snatch him anyway...
		if ( NPC->enemy && NPC->enemy->client )
		{
			vec3_t dir2Enemy;
			VectorSubtract( NPC->enemy->r.currentOrigin, NPC->r.currentOrigin, dir2Enemy );
			if ( dir2Enemy[2] < 30 )
			{
				dir2Enemy[2] = 30;
			}
			if ( g_spskill.integer > 0 )
			{
				float enemyDist = VectorNormalize( dir2Enemy );
				//FIXME: tone this down, smaller radius
				if ( enemyDist < 200 && NPC->enemy->client->ps.groundEntityNum != ENTITYNUM_NONE )
				{
					float throwStr = ((200-enemyDist)*0.4f)+20;
					if ( throwStr > 45 )
					{
						throwStr = 45;
					}
					G_Throw( NPC->enemy, dir2Enemy, throwStr );
					if ( g_spskill.integer > 1 )
					{//knock them down, too
						if ( NPC->enemy->health > 0 
							&& Q_flrand( 50, 150 ) > enemyDist )
						{//knock them down
							G_Knockdown( NPC->enemy, NPC, dir2Enemy, 300, qtrue );
							if ( NPC->enemy->s.number < level.maxclients )
							{//make the player look up at me
								vec3_t vAng;
								vectoangles( dir2Enemy, vAng );
								VectorSet( vAng, AngleNormalize180(vAng[PITCH])*-1, NPC->enemy->client->ps.viewangles[YAW], 0 );
								SetClientViewAngle( NPC->enemy, vAng );
							}
						}
					}
				}
			}
		}
	}
	else
	{
		NPC->genericValue11 = NPC->enemy->s.userInt2;
		NPC->genericValue12 = NPC->enemy->r.contents;
		NPC->genericValue13 = NPC->enemy->clipmask;
		NPC->genericValue14 = NPC->enemy->client ?
			NPC->enemy->client->ps.persistant[PERS_SPAWN_COUNT] : 0;
		NPC->genericValue15 = NPC->enemy->s.number + 1;
		NPC->enemy->activator = NPC; // ownership is validated again at swallow completion.
		NPC->activator = NPC->enemy;//remember him
		//this guy isn't going anywhere anymore
		NPC->enemy->r.contents = 0;
		NPC->enemy->clipmask = 0;

		if ( NPC->activator->client )
		{
			//NPC->activator->client->ps.SaberDeactivateTrail(0);
			NPC->client->ps.eFlags2 |= EF2_GENERIC_NPC_FLAG;//wahoo fix - to get it to stick in the mouth
			NPC->activator->client->ps.eFlags2 |= EF2_HELD_BY_MONSTER;//EF_HELD_BY_SAND_CREATURE;//wahoo fix
			if ( NPC->activator->health > 0 && NPC->activator->client )
			{
				G_AddEvent( NPC->activator, Q_irand(EV_DEATH1, EV_DEATH3), 0 );
				NPC_SetAnim(NPC->activator, SETANIM_LEGS, BOTH_SWIM_IDLE1, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
				NPC_SetAnim(NPC->activator, SETANIM_TORSO, BOTH_FALLDEATH1, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
				if ( NPC->activator->NPC )
				{//no more thinking for you
					NPC->activator->NPC->nextBStateThink = Q3_INFINITE;
				}
			}
			/*
			if ( !NPC->activator->s.number )
			{
				cg.overrides.active |= (CG_OVERRIDE_3RD_PERSON_CDP|CG_OVERRIDE_3RD_PERSON_RNG);
				cg.overrides.thirdPersonCameraDamp = 0;
				cg.overrides.thirdPersonRange = 120;
			}
			*/
		}
		else
		{
			NPC->client->ps.eFlags2 |= EF2_GENERIC_NPC_FLAG;//wahoo fix - to get it to stick in the mouth
			NPC->activator->s.eFlags2 |= EF2_HELD_BY_MONSTER;//EF_HELD_BY_SAND_CREATURE;//wahoo fix
		}
	}
}

float SandCreature_EntScore( gentity_t *ent )
{
	float moveSpeed, dist;

	if ( ent->client )
	{
		moveSpeed = VectorLengthSquared( ent->client->ps.velocity );
	}
	else
	{
		moveSpeed = VectorLengthSquared( ent->s.pos.trDelta );
	}
	dist = DistanceSquared( NPC->r.currentOrigin, ent->r.currentOrigin );
	return (moveSpeed-dist);
}

void SandCreature_SeekEnt( gentity_t *bestEnt, float score )
{
	NPCInfo->enemyLastSeenTime = level.time;
	VectorCopy( bestEnt->r.currentOrigin, NPCInfo->enemyLastSeenLocation );
	NPC_SetMoveGoal( NPC, NPCInfo->enemyLastSeenLocation, 0, qfalse, -1, NULL );
	if ( score > MIN_SCORE )
	{
		NPC->enemy = bestEnt;
	}
}

void SandCreature_CheckMovingEnts( void )
{
	gentity_t	*radiusEnt;
	gentity_t	*bestEnt = NULL;
	int			numEnts;
	const float	radius = NPCInfo->stats.earshot;
	int			i;
	vec3_t		mins, maxs;
	float bestScore = MIN_SCORE;
	float checkScore;
	int			*iradiusEnts;
	const int queryBytes = OBP_MAX_SPATIAL_QUERY_ENTITIES * sizeof(*iradiusEnts);

	for ( i = 0; i < 3; i++ )
	{
		mins[i] = NPC->r.currentOrigin[i] - radius;
		maxs[i] = NPC->r.currentOrigin[i] + radius;
	}

	iradiusEnts = (int *)BG_TempAlloc(queryBytes);
	if (!iradiusEnts) return;
	numEnts = trap_EntitiesInBox( mins, maxs, iradiusEnts, OBP_MAX_SPATIAL_QUERY_ENTITIES );

	for ( i = 0; i < numEnts; i++ )
	{
		radiusEnt = &g_entities[iradiusEnts[i]];

		if ( !radiusEnt->inuse )
		{
			continue;
		}
		
		if ( radiusEnt == NPC )
		{//Skip the itself
			continue;
		}
		
		if ( radiusEnt->client == NULL )
		{//must be a client
			if ( radiusEnt->s.eType != ET_MISSILE
				|| radiusEnt->s.weapon != WP_THERMAL )
			{//not a thermal detonator
				continue;
			}
		}
		else
		{
			if ( radiusEnt->health <= 0 ||
				(!radiusEnt->NPC && radiusEnt->client->sess.sessionTeam == TEAM_SPECTATOR) )
				continue;
			if ( (radiusEnt->client->ps.eFlags2&EF2_HELD_BY_MONSTER) )
			{//can't be one being held
				continue;
			}

			/*if ( (radiusEnt->client->ps.eFlags&EF_HELD_BY_WAMPA) )
			{//can't be one being held
				continue;
			}

			if ( (radiusEnt->client->ps.eFlags&EF_HELD_BY_SAND_CREATURE) )
			{//can't be one being held
				continue;
			}*/

			if ( (radiusEnt->s.eFlags&EF_NODRAW) )
			{//not if invisible
				continue;
			}

			if ( radiusEnt->client->ps.groundEntityNum != ENTITYNUM_WORLD )
			{//not on the ground
				continue;
			}

			if ( radiusEnt->client->NPC_class == CLASS_SAND_CREATURE )
			{
				continue;
			}
		}

		if ( (radiusEnt->flags&FL_NOTARGET) )
		{
			continue;
		}
		/*
		if ( radiusEnt->client && (radiusEnt->client->NPC_class == CLASS_RANCOR || radiusEnt->client->NPC_class == CLASS_ATST ) )
		{//can't grab rancors or atst's
			continue;
		}
		*/
		// A negative distance-weighted score can still be audible. Do not
		// promote stationary players/thermal detonators to movement targets.
		if ( radiusEnt->client ?
			VectorLengthSquared(radiusEnt->client->ps.velocity) <= 1.0f :
			VectorLengthSquared(radiusEnt->s.pos.trDelta) <= 1.0f )
			continue;
		checkScore = SandCreature_EntScore( radiusEnt );
		//FIXME: take mass into account too?  What else?
		if ( checkScore > bestScore )
		{
			bestScore = checkScore;
			bestEnt = radiusEnt;
		}
	}
	BG_TempFree(queryBytes);
	if ( bestEnt )
	{
		SandCreature_SeekEnt( bestEnt, bestScore );
	}
}

void SandCreature_SeekAlert( int alertEvent )
{
	alertEvent_t *alert;
	if (alertEvent < 0 || alertEvent >= level.numAlertEvents || alertEvent >= MAX_ALERT_EVENTS ||
		(NPCInfo->scriptFlags & SCF_IGNORE_ALERTS) || (NPCInfo->aiFlags & NPCAI_LOCKEDENEMY) ||
		trap_ICARUS_TaskIDPending(NPC, TID_MOVE_NAV)) return;
	alert = &level.alertEvents[alertEvent];
	if (alert->ID <= NPCInfo->lastAlertID) return;
	NPCInfo->lastAlertID = alert->ID;
	NPCInfo->enemyLastSeenTime = level.time;
	VectorCopy(alert->position, NPCInfo->enemyLastSeenLocation);
	NPC_SetMoveGoal(NPC, NPCInfo->enemyLastSeenLocation, 0, qfalse, -1, NULL);
}

static int SandCreature_NewAlert( void )
{
	int i, best = -1;
	const float earshotSq = NPCInfo->stats.earshot * NPCInfo->stats.earshot;
	if ((NPCInfo->scriptFlags & SCF_IGNORE_ALERTS) || (NPCInfo->aiFlags & NPCAI_LOCKEDENEMY) ||
		trap_ICARUS_TaskIDPending(NPC, TID_MOVE_NAV)) return -1;
	/* The common query excludes only one ID: a louder old event can then
	 * hide a newer sound, or alternate the worm between old goals. Retain
	 * its sand-specific ground/earshot rules and priority, but consume each
	 * vibration once and consider all newer events. Quietness/LOS do not
	 * affect this class's ground sensing. */
	for (i = level.numAlertEvents - 1; i >= 0; --i)
	{
		alertEvent_t *alert = &level.alertEvents[i];
		if (alert->ID <= NPCInfo->lastAlertID || alert->owner == NPC || alert->type != AET_SOUND ||
			!alert->onGround || alert->level < AEL_MINOR ||
			(best >= 0 && alert->level <= level.alertEvents[best].level) ||
			DistanceSquared(alert->position, NPC->r.currentOrigin) > earshotSq) continue;
		best = i;
	}
	return best;
}

void SandCreature_CheckAlerts( void )
{
	const int best = SandCreature_NewAlert();
	if (best >= 0) SandCreature_SeekAlert(best);
}

float SandCreature_DistSqToGoal( qboolean goalIsEnemy )
{
	float goalDistSq;
	if ( !NPCInfo->goalEntity || goalIsEnemy )
	{
		if ( !NPC->enemy )
		{
			return Q3_INFINITE;
		}
		NPCInfo->goalEntity = NPC->enemy;
	}

	if ( NPCInfo->goalEntity->client )
	{
		goalDistSq = DistanceSquared( NPC->r.currentOrigin, NPCInfo->goalEntity->r.currentOrigin );
	}
	else
	{
		vec3_t gOrg;
		VectorCopy( NPCInfo->goalEntity->r.currentOrigin, gOrg );
		gOrg[2] -= (NPC->r.mins[2]-NPCInfo->goalEntity->r.mins[2]);//moves the gOrg up/down to make it's origin seem at the proper height as if it had my mins
		goalDistSq = DistanceSquared( NPC->r.currentOrigin, gOrg );
	}
	return goalDistSq;
}

/* Keep the original close horizontal grab range. On a slope, the wide
 * burrow hull and the narrower victim hull rest at different origin heights.
 * Compare their support points on the same walkable ground plane instead of
 * treating that hull-height difference as a gap between the actors. */
static qboolean SandCreature_CanAttack( gentity_t *enemy )
{
	vec3_t delta, bottom;
	trace_t ground, reach;
	float supportDelta;
	int i;

	if (!SandCreature_CanConsume(NPC, enemy, qfalse)) return qfalse;
	VectorSubtract(enemy->r.currentOrigin, NPC->r.currentOrigin, delta);
	if (delta[0]*delta[0] + delta[1]*delta[1] >= MIN_ATTACK_DIST_SQ)
		return qfalse;

	if (VectorLengthSquared(delta) >= MIN_ATTACK_DIST_SQ)
	{
		/* The slope correction applies only to grounded clients. It must not
		 * turn airborne prey or actors on a raised platform into close targets. */
		if (!enemy->client || enemy->client->ps.groundEntityNum != ENTITYNUM_WORLD ||
			NPC->client->ps.groundEntityNum != ENTITYNUM_WORLD)
			return qfalse;
		VectorCopy(NPC->r.currentOrigin, bottom);
		bottom[2] -= 2.0f;
		trap_Trace(&ground, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs,
			bottom, NPC->s.number, NPC->clipmask);
		if (ground.startsolid || ground.allsolid || ground.fraction == 1.0f ||
			ground.entityNum != ENTITYNUM_WORLD || ground.plane.normal[2] < 0.7f)
			return qfalse;

		VectorSubtract(enemy->r.currentOrigin, ground.endpos, delta);
		supportDelta = DotProduct(delta, ground.plane.normal);
		for (i = 0; i < 3; ++i)
		{
			if (ground.plane.normal[i] >= 0.0f)
				supportDelta += (enemy->r.mins[i] - NPC->r.mins[i]) * ground.plane.normal[i];
			else
				supportDelta += (enemy->r.maxs[i] - NPC->r.maxs[i]) * ground.plane.normal[i];
		}
		if (fabs(supportDelta) > 1.0f)
			return qfalse;
	}

	/* Even a close target cannot be pulled through a wall or intervening
	 * world brush. Body collision is excluded because the worm is burrowing. */
	trap_Trace(&reach, NPC->r.currentOrigin, vec3_origin, vec3_origin,
		enemy->r.currentOrigin, NPC->s.number, NPC->clipmask);
	return !reach.startsolid && !reach.allsolid && reach.fraction == 1.0f;
}

void SandCreature_Chase( void )
{
	float enemyDistSq;
	qboolean locked = (NPCInfo->aiFlags & NPCAI_LOCKEDENEMY) != 0;
	gentity_t *enemy = NPC->enemy;

	if (!enemy || !enemy->inuse || (enemy->client &&
		(enemy->health <= 0 || (enemy->client->ps.eFlags2 & EF2_HELD_BY_MONSTER) ||
		 (!enemy->NPC && enemy->client->sess.sessionTeam == TEAM_SPECTATOR))))
	{
		NPC->enemy = NULL;
		NPCInfo->goalEntity = NULL;
		return;
	}

	// The t1_danger/sand_trap script locks border worms onto the player.
	// They must follow the CURRENT target, even if stationary or airborne.
	// Normal worms pursue only a remembered vibration, not an omniscient target.
	if (locked)
	{
		NPCInfo->enemyLastSeenTime = level.time;
		VectorCopy(enemy->r.currentOrigin, NPCInfo->enemyLastSeenLocation);
		NPCInfo->goalEntity = enemy;
	}
	else
	{
		if ((!enemy->client || enemy->client->ps.groundEntityNum == ENTITYNUM_WORLD) &&
			SandCreature_EntScore(enemy) >= MIN_SCORE &&
			(enemy->client ? VectorLengthSquared(enemy->client->ps.velocity) :
			 VectorLengthSquared(enemy->s.pos.trDelta)) > 1.0f)
		{
			SandCreature_SeekEnt(enemy, 0);
		}
		if (level.time - NPCInfo->enemyLastSeenTime > 10000)
		{
			NPC->enemy = NULL;
			NPCInfo->goalEntity = NULL;
			return;
		}
		if (level.time - NPCInfo->enemyLastSeenTime > 5000)
		{
			SandCreature_CheckAlerts();
			SandCreature_CheckMovingEnts();
			enemy = NPC->enemy;
			if (!enemy || !enemy->inuse) return;
		}
	}

	// Do not replace the remembered goal with the live enemy just to measure
	// attack distance; that silently breaks the vibration-based hunt state.
	enemyDistSq = DistanceSquared(NPC->r.currentOrigin, enemy->r.currentOrigin);
	if (NPCInfo->goalEntity && SandCreature_DistSqToGoal(qfalse) >= MIN_ATTACK_DIST_SQ &&
		(level.time - NPCInfo->enemyLastSeenTime) <= 3000)
	{
		ucmd.buttons &= ~BUTTON_WALKING;
		if (SandCreature_Move()) SandCreature_MoveEffect();
	}
	else if (!locked && (level.time - NPCInfo->enemyLastSeenTime) <= 5000 &&
		SandCreature_NewAlert() >= 0)
	{
		SandCreature_MoveEffect();
	}

	if (TIMER_Done(NPC, "breaching") && SandCreature_CanAttack(enemy))
	{
		if (enemy->client)
		{
			NPCInfo->desiredYaw = enemy->client->ps.viewangles[YAW];
			NPC->client->ps.viewangles[YAW] = NPCInfo->desiredYaw;
		}
		ucmd.forwardmove = ucmd.rightmove = 0;
		VectorClear(NPC->client->ps.moveDir);
		SandCreature_Attack(qfalse);
	}
	else if (!locked && enemyDistSq < MAX_MISS_DIST_SQ && enemyDistSq > MIN_MISS_DIST_SQ &&
		enemy->client && TIMER_Done(NPC, "breaching") && TIMER_Done(NPC, "missDebounce") &&
		!VectorCompare(NPC->pos1, NPC->r.currentOrigin) && !Q_irand(0, 10))
	{
		SandCreature_Attack(qtrue);
		VectorCopy(NPC->r.currentOrigin, NPC->pos1);
		TIMER_Set(NPC, "missDebounce", Q_irand(3000, 10000));
	}
}

void SandCreature_Hunt( void )
{
	SandCreature_CheckAlerts();
	SandCreature_CheckMovingEnts();
	//If we have somewhere to go, then do that
	//FIXME: keeps chasing goalEntity even when it's already reached it...?
	if ( NPCInfo->goalEntity 
		&& SandCreature_DistSqToGoal( qfalse ) >= MIN_ATTACK_DIST_SQ )
	{
		ucmd.buttons |= BUTTON_WALKING;
		if ( SandCreature_Move() )
		{
			SandCreature_MoveEffect();
		}
	}
	else
	{
		NPC_ReachedGoal();
	}
}

void SandCreature_Sleep( void )
{
	SandCreature_CheckAlerts();
	SandCreature_CheckMovingEnts();
	//FIXME: keeps chasing goalEntity even when it's already reached it!
	if ( NPCInfo->goalEntity 
		&& SandCreature_DistSqToGoal( qfalse ) >= MIN_ATTACK_DIST_SQ )
	{
		ucmd.buttons |= BUTTON_WALKING;
		if ( SandCreature_Move() )
		{
			SandCreature_MoveEffect();
		}
	}
	else
	{
		NPC_ReachedGoal();
	}
	/*
	if ( UpdateGoal() )
	{
		ucmd.buttons |= BUTTON_WALKING;
		//FIXME: Sand Creatures look silly using waypoints when they can go straight to the goal
		if ( SandCreature_Move() )
		{
			SandCreature_MoveEffect();
		}
	}
	*/
}

void	SandCreature_PushEnts()
{
  	int			numEnts;
	gentity_t*	radiusEnt;
	const float	radius = 70;
	vec3_t		mins, maxs;
	vec3_t		smackDir;
	float		smackDist;
	int			i, entIndex;
	int			*iradiusEnts;
	const int queryBytes = OBP_MAX_SPATIAL_QUERY_ENTITIES * sizeof(*iradiusEnts);

	for (i = 0; i < 3; i++ )
	{
		mins[i] = NPC->r.currentOrigin[i] - radius;
		maxs[i] = NPC->r.currentOrigin[i] + radius;
	}

	iradiusEnts = (int *)BG_TempAlloc(queryBytes);
	if (!iradiusEnts) return;
	numEnts = trap_EntitiesInBox(mins, maxs, iradiusEnts, OBP_MAX_SPATIAL_QUERY_ENTITIES);
	for (entIndex=0; entIndex<numEnts; entIndex++)
	{
		radiusEnt = &g_entities[iradiusEnts[entIndex]];

		// Only Clients
		//--------------
		if (!radiusEnt || !radiusEnt->client || radiusEnt==NPC)
		{
			continue;
		}

		// Do The Vector Distance Test
		//-----------------------------
		VectorSubtract(radiusEnt->r.currentOrigin, NPC->r.currentOrigin, smackDir);
		smackDist = VectorNormalize(smackDir);
		if (smackDist<radius)
		{
 			G_Throw(radiusEnt, smackDir, 90);
		}
	}
	BG_TempFree(queryBytes);
}

void NPC_BSSandCreature_Default( void )
{
	qboolean visible = qfalse;
	gentity_t *held;
	/* An authored protection/vehicle/duel change can happen during the
	 * animation. Release immediately, before pain or attack timers delay it. */
	if (NPC->genericValue15 < 0) return;
	if (NPC->genericValue15 > 0)
	{
		held = SandCreature_HeldVictim(NPC);
		if (!held || !SandCreature_CanConsume(NPC, held, qtrue))
			SandCreature_ReleaseVictim(NPC);
	}
	if (NPC->health <= 0) return;
	
	//clear it every frame, will be set if we actually move this frame...
	NPC->s.loopSound = 0;

	if ( NPC->health > 0 && TIMER_Done( NPC, "breaching" ) )
	{//go back to non-solid mode
		if ( NPC->r.contents )
		{
			NPC->r.contents = 0;
		}
		if ( NPC->clipmask == MASK_NPCSOLID )
		{
			NPC->clipmask = CONTENTS_SOLID|CONTENTS_MONSTERCLIP;
		}
		if ( TIMER_Done( NPC, "speaking" ) )
		{
			G_SoundOnEnt( NPC, CHAN_VOICE, va( "sound/chars/sand_creature/voice%d.mp3", Q_irand( 1, 3 ) ) );
			TIMER_Set( NPC, "speaking", Q_irand( 3000, 10000 ) );
		}
	}
	else
	{//still in breaching anim
		visible = qtrue;
		//FIXME: maybe push things up/away and maybe knock people down when doing this?
		//FIXME: don't turn while breaching?
		//FIXME: move faster while breaching?
		//NOTE: shaking now done whenever he moves
	}

	//FIXME: when in start and end of attack/pain anims, need ground disturbance effect around him
	// NOTENOTE: someone stubbed this code in, so I figured I'd use it.  The timers are all weird, ie, magic numbers that sort of work, 
	//	but maybe I'll try and figure out real values later if I have time.
	if ( NPC->client->ps.legsAnim == BOTH_ATTACK1
		|| NPC->client->ps.legsAnim == BOTH_ATTACK2 ) 
	{//FIXME: get start and end frame numbers for this effect for each of these anims
		vec3_t	up={0,0,1};
		vec3_t org;
		VectorCopy( NPC->r.currentOrigin, org );
		org[2] -= 40; 
		if ( NPC->client->ps.legsTimer > 3700 )
		{
//			/*wahoo change to effect id*/G_PlayEffectID( G_EffectIndex( "env/sand_dive"  ), NPC->r.currentOrigin, up );
			/*wahoo change to effect id*/G_PlayEffectID( G_EffectIndex( "env/sand_spray"  ), org, up );
		}
		else if ( NPC->client->ps.legsTimer > 1600 	&& NPC->client->ps.legsTimer < 1900 )
		{
			/*wahoo change to effect id*/G_PlayEffectID( G_EffectIndex( "env/sand_spray"  ), org, up );
		}
		///*wahoo change to effect id*/G_PlayEffectID( G_EffectIndex( "env/sand_attack_breach" ), org, up );
	}
	

	if ( !TIMER_Done( NPC, "pain" ) )
	{
		visible = qtrue;
	}
	else if ( !TIMER_Done( NPC, "attacking" ) )
	{
		visible = qtrue;
	}
	else
	{
		if (NPC->activator && NPC->genericValue15 > 0)
		{
			if (!SandCreature_FinishVictim()) return;
			if (NPC->activator) return;
		}

		if (!NPC->enemy && (NPCInfo->aiFlags & NPCAI_LOCKEDENEMY) &&
			BG_IsCooperativeGametype(g_gametype.integer))
		{
			gentity_t *player = G_CampaignPlayer();
			if (player && !(player->client->ps.eFlags2 & EF2_HELD_BY_MONSTER) &&
				!(player->flags & FL_NOTARGET))
				NPC->enemy = player;
		}
		if ( NPC->enemy )
		{
			SandCreature_Chase();
			if (!NPC) return;
		}
		else if ( (level.time - NPCInfo->enemyLastSeenTime) < 5000 )//FIXME: should make this able to be variable
		{//we were alerted recently, move towards there and look for footsteps, etc.
			SandCreature_Hunt();
		}
		else
		{//no alerts, sleep and wake up only by alerts
			//FIXME: keeps chasing goalEntity even when it's already reached it!
			SandCreature_Sleep();
		}
	}
	NPC_UpdateAngles( qtrue, qtrue );
	if ( !visible )
	{
		NPC->client->ps.eFlags |= EF_NODRAW;
		NPC->s.eFlags |= EF_NODRAW;
	}
	else
	{
		NPC->client->ps.eFlags &= ~EF_NODRAW;
		NPC->s.eFlags &= ~EF_NODRAW;

		SandCreature_PushEnts();
	}
}

//FIXME: need pain behavior of sticking up through ground, writhing and screaming
//FIXME: need death anim like pain, but flopping aside and staying above ground...
//[/NPCSandCreature]

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_NPC_AI_Sand_creature
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_NPC_AI_Sand_creature
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */
